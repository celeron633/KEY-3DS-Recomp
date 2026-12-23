@echo off
setlocal
cd /d "%~dp0..\.." || exit /b 1
if not exist "local\dumped\Kirby's Extra Epic Yarn.cci" (
    echo Missing BE4E USA cartridge dump in local\dumped.
    exit /b 1
)
call "%~dp0msvc.cmd" || exit /b 1
if not exist "local\game\generated\lookup.c" (
    call "%~dp0generate.cmd" || exit /b 1
)
call "%~dp0build-module.cmd" || exit /b 1
call "%~dp0build.cmd" || exit /b 1
cmake --build local\build\host --target check_fallback -j 5 || exit /b 1
python scripts\package.py || exit /b 1
