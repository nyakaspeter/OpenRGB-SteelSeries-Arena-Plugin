$ErrorActionPreference = 'Stop'
Set-Location $PSScriptRoot
New-Item -ItemType Directory -Force dist | Out-Null
Copy-Item build/OpenRGBSteelSeriesArena.dll dist/
$project = @('Arena.cpp','Arena.h','Arena.json','Arena.pro','Model.h','CAPTURES.md','tools','Controller.h','Protocol.h',
             'LICENSE','HIDAPI-LICENSE.txt','README.md','tests','build.cmd','dependencies.ps1',
             'package.ps1','.gitignore','.github')
$rgb = @('LICENSE','OpenRGBPluginInterface.h','filesystem.h','LogManager.h','StringUtils.cpp',
         'StringUtils.h','RGBController/RGBController.h','RGBController/RGBController.cpp',
         'RGBController/RGBControllerInterface.h','RGBController/RGBController_Virtual.h',
         'RGBController/RGBController_Virtual.cpp','dependencies/json/nlohmann/json.hpp') |
         ForEach-Object { "deps/OpenRGB/$_" }
$hid = Get-ChildItem deps/hidapi/windows/*.c,deps/hidapi/windows/*.h,deps/hidapi/hidapi/*.h,deps/hidapi/LICENSE*.txt |
       ForEach-Object { Resolve-Path -Relative $_.FullName }
tar.exe -a -cf dist/source.zip @project @rgb @hid
if ($LASTEXITCODE) { throw 'Source archive failed' }
tar.exe -a -cf dist/openrgb-steelseries-arena-0.5.1-OpenRGB-1.1-win64.zip LICENSE HIDAPI-LICENSE.txt README.md CAPTURES.md -C dist OpenRGBSteelSeriesArena.dll source.zip
if ($LASTEXITCODE) { throw 'Distribution archive failed' }
Get-FileHash dist/*.dll,dist/*.zip -Algorithm SHA256
