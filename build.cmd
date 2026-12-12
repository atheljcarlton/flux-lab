@echo off
setlocal
cd /d "%~dp0"
if /i "%VSCMD_ARG_TGT_ARCH%"=="x64" goto build
set "vswhere=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%vswhere%" goto missing
for /f "usebackq tokens=*" %%i in (`"%vswhere%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "vsroot=%%i"
if not defined vsroot goto missing
call "%vsroot%\VC\Auxiliary\Build\vcvars64.bat" || exit /b 1
:build
rc /nologo engine.rc || exit /b 1
cl /nologo /std:c++20 /EHsc /O2 /arch:AVX2 /fp:precise /MT /utf-8 main.cpp engine.res /Fe:Flux.exe /link /SUBSYSTEM:WINDOWS opengl32.lib user32.lib gdi32.lib shell32.lib comdlg32.lib
exit /b %errorlevel%
:missing
echo Install the Visual Studio C++ desktop tools and Windows SDK, or run from an x64 Native Tools prompt.
exit /b 1
