# SPDX-License-Identifier: GPL-2.0-or-later
# Run from an x86 MSVC developer shell with Qt 6.8.3 host tools on PATH.
$ErrorActionPreference = 'Stop'
Set-Location "$PSScriptRoot/.."
if($env:VSCMD_ARG_TGT_ARCH -ne 'x86'){ throw 'Use an x86 developer shell' }
function Check-Step { if($LASTEXITCODE){ throw "Build step failed ($LASTEXITCODE)" } }
$qt = qmake -query QT_INSTALL_PREFIX
if((qmake -query QT_VERSION) -ne '6.8.3'){ throw 'Expected Qt 6.8.3' }
if(!(Test-Path deps/host32.zip)){
    curl.exe -fsSL https://codeberg.org/OpenRGB/OpenRGB/releases/download/release_1.1/OpenRGB_1.1_Windows_32_8e16de2.zip -o deps/host32.zip
    Check-Step
}
if((Get-FileHash deps/host32.zip).Hash -ne '27B1E68E65107C4976C898A0214B752DE576FDFC2F01C18559BDF05697E7C8BC'){throw 'Unexpected OpenRGB x86 archive'}
New-Item -Type Directory -Force deps/host32,build/x86 | Out-Null
tar.exe -xf deps/host32.zip -C deps/host32
Check-Step
$runtime = (Resolve-Path 'deps/host32/OpenRGB Windows 32-bit').Path
Set-Location build/x86
# Use Qt headers and moc from the host kit, but link only against the x86
# exports from the matching OpenRGB release. No Qt DLLs are redistributed.
$libs = @()
foreach($name in 'Qt6Core','Qt6Gui','Qt6Widgets'){
    $dll = "$runtime\$name.dll"
    $exports = dumpbin /nologo /exports $dll | ForEach-Object {
        if($_ -match '^\s+\d+\s+\w+\s+[0-9A-Fa-f]{8}\s+(\S+)'){ $Matches[1] }
    }
    Check-Step
    @("LIBRARY $name.dll", 'EXPORTS') + $exports | Set-Content "$name.def" -Encoding ascii
    lib.exe /nologo /machine:x86 "/def:$name.def" "/out:$name.lib"
    Check-Step
    $libs += "$name.lib"
}
$rgb = '../../deps/OpenRGB'
$flags = @('/nologo','/MD','/O2','/std:c++17','/Zc:__cplusplus','/permissive-','/utf-8','/EHsc')
$defs = @('-DUNICODE','-D_UNICODE','-DWIN32','-D_ENABLE_EXTENDED_ALIGNED_STORAGE','-DHID_API_NO_EXPORT_DEFINE',
          '-DNDEBUG','-DQT_NO_DEBUG','-DQT_WIDGETS_LIB','-DQT_GUI_LIB','-DQT_CORE_LIB')
$inc = @('-I../..',"-I$rgb","-I$rgb/RGBController","-I$rgb/dependencies/json",'-I../../deps/hidapi/hidapi',
         "-I$qt/include","-I$qt/include/QtWidgets","-I$qt/include/QtGui","-I$qt/include/QtCore","-I$qt/mkspecs/win32-msvc")
moc.exe @defs @inc -DQT_PLUGIN --compiler-flavor=msvc ../../Arena.h -o moc_Arena.cpp
Check-Step
cl.exe @flags @defs @inc /DQT_PLUGIN /D_WINDLL /c ../../Arena.cpp moc_Arena.cpp ../../tests/fake.cpp
Check-Step
cl.exe /nologo /MD /O2 /DHID_API_NO_EXPORT_DEFINE /I../../deps/hidapi/hidapi /c ../../deps/hidapi/windows/hid.c
Check-Step
link.exe /nologo /dll /out:OpenRGBSteelSeriesArena.dll Arena.obj moc_Arena.obj hid.obj @libs
Check-Step
link.exe /nologo /dll /out:TestArena.dll Arena.obj moc_Arena.obj fake.obj @libs
Check-Step
cl.exe @flags @defs @inc ../../tests/protocol.cpp /Fe:protocol.exe
Check-Step
.\protocol.exe
Check-Step
cl.exe @flags @defs @inc ../../tests/integration.cpp "$rgb/RGBController/RGBController.cpp" "$rgb/RGBController/RGBController_Virtual.cpp" "$rgb/StringUtils.cpp" @libs /Fe:integration.exe
Check-Step
$env:PATH = "$runtime;$env:PATH"
$env:QT_PLUGIN_PATH = $runtime
$env:QT_QPA_PLATFORM = 'windows'
.\integration.exe
Check-Step
