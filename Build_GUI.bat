@echo off
setlocal EnableExtensions DisableDelayedExpansion
cd /d "%~dp0" || exit /b 1
if exist "%ProgramFiles%\CMake\bin\cmake.exe" set "PATH=%ProgramFiles%\CMake\bin;%PATH%"
if exist "C:\msys64\ucrt64\bin\g++.exe" if exist "C:\msys64\ucrt64\bin\mingw32-make.exe" set "PATH=C:\msys64\ucrt64\bin;%PATH%"
where g++.exe >nul 2>&1
if errorlevel 1 if exist "C:\msys64\mingw64\bin\g++.exe" set "PATH=C:\msys64\mingw64\bin;%PATH%"
where cmake.exe >nul 2>&1 || goto missing
where g++.exe >nul 2>&1 || goto missing
where mingw32-make.exe >nul 2>&1 || goto missing
echo Configuring native GUI preview...
cmake -S gui/win32_preview -B build/gui_preview -G "MinGW Makefiles" -DCMAKE_BUILD_TYPE=Release
if errorlevel 1 goto failed
cmake --build build/gui_preview --parallel
if errorlevel 1 goto failed
if not exist "build\gui_preview\arrCPROPEP_frontend_preview.exe" goto failed
echo Build complete. Double-click Launch_GUI_Preview.bat.
pause
exit /b 0
:missing
echo CMake, g++ or mingw32-make not found. Install MinGW-w64 C++ tools and add them to PATH.
pause
exit /b 1
:failed
echo GUI build failed. If switching compilers, remove build\gui_preview and try again.
pause
exit /b 1
