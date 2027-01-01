@echo off
setlocal
cd /d "%~dp0"
if not exist build mkdir build
cd build
qmake ..\Arena.pro CONFIG+=release -o Makefile.arena || exit /b 1
nmake /NOLOGO /F Makefile.arena || exit /b 1
qmake ..\Arena.pro CONFIG+=release CONFIG+=fake_hid -o Makefile.arena.fake || exit /b 1
nmake /NOLOGO /F Makefile.arena.fake || exit /b 1
cl /nologo /EHsc /std:c++17 /MD /O2 /I.. ..\tests\protocol.cpp /Fe:protocol.exe || exit /b 1
protocol.exe || exit /b 1
qmake ..\tests\integration.pro CONFIG+=release -o Makefile.test || exit /b 1
nmake /NOLOGO /F Makefile.test || exit /b 1
integration.exe || exit /b 1
