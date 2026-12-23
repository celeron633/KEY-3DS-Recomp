@echo off
setlocal
cd /d "%~dp0..\.." || exit /b 1
call "%~dp0msvc.cmd" || exit /b 1
python scripts\sdk.py || exit /b 1
cmake -S . -B local\build\host -G Ninja -DCMAKE_BUILD_TYPE=Release -DKEY_BUILD_HOST=ON -DKEY_BUILD_MODULE=OFF || exit /b 1
cmake --build local\build\host --target key3ds -j 5 || exit /b 1
