@echo off
setlocal
pushd "%~dp0" || exit /b 1
set "KEY3DS_HOME=data"
set "KEY3DS_STATE_DIR=data\state"
set "KEY3DS_SCALE=2"
set "KEY3DS_ASYNC_GPU="
set "KEY3DS_HIDDEN="
set "KEY3DS_HEADLESS="
set "KEY3DS_DUMP_FRAMES="
set "KEY3DS_PRESS="
set "KEY3DS_WINDOW_SCREENSHOT="
if /i "%~1"=="--check" (
    set "KEY3DS_HOME=check"
    set "KEY3DS_STATE_DIR=check\state"
    set "KEY3DS_HIDDEN=1"
    set "SDL_AUDIO_DRIVER=dummy"
    set "KEY3DS_WINDOW_SCREENSHOT=title_:600:1:1"
)
".\KEY-3DS.exe" --play "game.cci"
set "result=%errorlevel%"
popd
exit /b %result%
