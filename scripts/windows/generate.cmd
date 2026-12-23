@echo off
setlocal
cd /d "%~dp0..\.." || exit /b 1
call "%~dp0msvc.cmd" || exit /b 1
where cargo.exe >nul 2>&1
if errorlevel 1 (
    set "PATH=%CD%\local\probe\rustup\toolchains\stable-x86_64-pc-windows-msvc\bin;%PATH%"
    set "CARGO_HOME=%CD%\local\probe\cargo"
)
set "CARGO_TARGET_DIR=%CD%\local\build\tools"
cargo build --release --locked || exit /b 1
python scripts\generate.py %* || exit /b 1
