@echo off
setlocal EnableExtensions DisableDelayedExpansion
pushd "%~dp0" || exit /b 1
if not exist "gui\batch_gui.py" goto wrongfolder
if not exist "CMakeLists.txt" goto wrongfolder
if exist "%ProgramFiles%\CMake\bin\cmake.exe" set "PATH=%ProgramFiles%\CMake\bin;%PATH%"
rem Prefer the existing compiler, otherwise discover common MSYS2 installations.
where gcc.exe >nul 2>&1
if not errorlevel 1 goto compiler_found
if exist "C:\msys64\ucrt64\bin\gcc.exe" set "PATH=C:\msys64\ucrt64\bin;%PATH%"
where gcc.exe >nul 2>&1
if not errorlevel 1 goto compiler_found
if exist "C:\msys64\mingw64\bin\gcc.exe" set "PATH=C:\msys64\mingw64\bin;%PATH%"
:compiler_found
if exist "build\bin\cpropep_batch.exe" goto launch
 echo [1/3] Checking build tools...
where cmake.exe >nul 2>&1 || goto missing
where gcc.exe >nul 2>&1 || goto missing
where mingw32-make.exe >nul 2>&1 || goto missing
 echo [2/3] Configuring and building...
cmake -S . -B build -G "MinGW Makefiles" -DCMAKE_BUILD_TYPE=Release > "build_windows.log" 2>&1
if errorlevel 1 goto failed
cmake --build build --parallel >> "build_windows.log" 2>&1
if errorlevel 1 goto failed
if not exist "build\bin\cpropep_batch.exe" goto failed
:launch
 echo [3/3] Starting desktop application...
py -3 gui\batch_gui.py
if errorlevel 1 goto python_failed
popd
exit /b 0
:missing
 echo ERROR: CMake, MinGW-w64 GCC or mingw32-make was not found.
 echo Install the Windows build tools, then run this launcher again.
 echo In the MSYS2 UCRT64 terminal, install:
 echo pacman -S --needed mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-cmake mingw-w64-ucrt-x86_64-make
 echo MSYS2: https://www.msys2.org/
 goto stop
:failed
 echo ERROR: Build failed or executable not generated.
 echo Log: "%CD%\build_windows.log"
if exist "build_windows.log" type "build_windows.log"
 echo If the source path contains non-ASCII characters or is on OneDrive,
 echo try extracting a fresh copy to C:\CPROPEP and retry.
 goto stop
:wrongfolder
 echo ERROR: Put this file in the extracted CPROPEP folder next to CMakeLists.txt.
 goto stop
:python_failed
 echo ERROR: GUI launch failed. Check the messages above.
:stop
pause
popd
exit /b 1
