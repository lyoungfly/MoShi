@echo off
setlocal
cd /d "%~dp0"
if not exist build mkdir build
windres -c 65001 -i src\app.rc -O coff -o build\res.o || exit /b 1
g++ -std=c++17 -O2 -municode -mwindows -static -s -Wall -Wextra -Wno-missing-field-initializers -Wno-unknown-pragmas -finput-charset=UTF-8 -o MoShi.exe src\main.cpp build\res.o -lgdiplus -lgdi32 -ld3d11 -ldxgi -ld3dcompiler_47 -luuid -ldwmapi -lshlwapi -lole32 -lshell32 -luser32 -lcomctl32 -lwtsapi32 || exit /b 1
echo Built %cd%\MoShi.exe
