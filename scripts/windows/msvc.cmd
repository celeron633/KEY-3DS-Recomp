@echo off
if defined VSCMD_VER if /i "%VSCMD_ARG_TGT_ARCH%"=="x64" exit /b 0
set "vswhere=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%vswhere%" exit /b 1
for /f "tokens=*" %%i in ('"%vswhere%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath') do set "be4e_vs=%%i"
if not defined be4e_vs (echo MSVC x64 build tools not found. & exit /b 1)
call "%be4e_vs%\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 1
exit /b 0
