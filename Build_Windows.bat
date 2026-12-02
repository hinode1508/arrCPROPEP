@echo off
cd /d "%~dp0"
cmake -S . -B build -G "MinGW Makefiles" -DCMAKE_BUILD_TYPE=Release
if errorlevel 1 goto fail
cmake --build build --parallel
if errorlevel 1 goto fail
echo Build complete. Launch Launch_GUI.bat.
pause
exit /b 0
:fail
echo Build failed. Ensure CMake and MinGW-w64 GCC and mingw32-make are on PATH.
pause
exit /b 1
