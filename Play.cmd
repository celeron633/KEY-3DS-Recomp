@echo off
setlocal
cd /d "%~dp0"
set "exe=%CD%\local\run\bin\KEY-3DS.exe"
set "rom=%CD%\local\dumped\Kirby's Extra Epic Yarn.cci"
if not exist "%exe%" (echo Run scripts\windows\build.cmd first. & exit /b 1)
if not exist "%rom%" (echo Missing BE4E USA CCI in local\dumped. & exit /b 1)
if not exist "%CD%\local\run\bin\modules\be4e.dll" (echo Run scripts\windows\build-module.cmd first. & exit /b 1)
set "KEY3DS_HOME=%CD%\local\run\play"
set "KEY3DS_ASYNC_GPU="
set "KEY3DS_HIDDEN="
set "KEY3DS_HEADLESS="
set "KEY3DS_DUMP_FRAMES="
set "KEY3DS_PRESS="
set "KEY3DS_WINDOW_SCREENSHOT="
set "KEY3DS_SCALE=2"
if "%~1"=="" goto play
if /i "%~1"=="--check" goto check
if /i "%~1"=="--stage" goto check
echo Usage: Play.cmd [--check ^| --stage]
exit /b 2
:play
set "KEY3DS_STATE_DIR=%KEY3DS_HOME%\state"
"%exe%" --play "%rom%"
exit /b %errorlevel%
:check
set "mode=check"
if /i "%~1"=="--stage" set "mode=stage"
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%CD%\tests\replay\run.ps1" -Mode "%mode%"
exit /b %errorlevel%


