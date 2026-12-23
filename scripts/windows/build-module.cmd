@echo off
setlocal
cd /d "%~dp0..\.." || exit /b 1
call "%~dp0msvc.cmd" || exit /b 1
cmake -S . -B local\build\module -G Ninja -DCMAKE_BUILD_TYPE=Release -DKEY_BUILD_HOST=OFF -DKEY_BUILD_MODULE=ON || exit /b 1
cmake --build local\build\module --target be4e -j 6 || exit /b 1
