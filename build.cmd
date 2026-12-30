@echo off
rem build.cmd       : build\version.dll and build\darkmode.ini
rem build.cmd test  : build, then run build\test\dll_test.exe
setlocal
cd /d "%~dp0"

set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%VSWHERE%" goto :no_vs
set "VSDIR="
for /f "usebackq delims=" %%i in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSDIR=%%i"
if not defined VSDIR goto :no_vs
rem vcvarsall.bat looks for vswhere.exe on PATH
set "PATH=%PATH%;%ProgramFiles(x86)%\Microsoft Visual Studio\Installer"
call "%VSDIR%\VC\Auxiliary\Build\vcvarsall.bat" amd64_x86 >nul || exit /b 1

if not exist build\obj mkdir build\obj
cl /nologo /utf-8 /W4 /O2 /MT /LD /Fobuild\obj\ src\version.cpp src\settings.cpp src\controls.cpp src\icons.cpp /link /DEF:src\version.def /OUT:build\version.dll /IMPLIB:build\obj\version.lib || exit /b 1
copy /y darkmode.ini build\ >nul || exit /b 1
if /i not "%~1"=="test" exit /b 0

if not exist build\test mkdir build\test
copy /y build\version.dll build\test\ >nul || exit /b 1
cl /nologo /utf-8 /W4 /MT /Fobuild\obj\ /Febuild\test\dll_test.exe tests\dll_test.c /link /DELAYLOAD:version.dll delayimp.lib || exit /b 1
build\test\dll_test.exe
exit /b %errorlevel%

:no_vs
echo Visual Studio with the "Desktop development with C++" workload was not found.
exit /b 1
