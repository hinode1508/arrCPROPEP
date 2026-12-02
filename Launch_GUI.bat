@echo off
setlocal EnableExtensions DisableDelayedExpansion
cd /d "%~dp0" || exit /b 1
if exist "C:\msys64\ucrt64\bin\g++.exe" set "PATH=C:\msys64\ucrt64\bin;%PATH%"
if exist "C:\msys64\mingw64\bin\g++.exe" set "PATH=%PATH%;C:\msys64\mingw64\bin"
if not exist "build\gui_preview\arrCPROPEP_frontend_preview.exe" (
    echo GUI executable not found. Run Build_Windows.bat first.
    pause
    exit /b 1
)
"build\gui_preview\arrCPROPEP_frontend_preview.exe"
if errorlevel 1 (
    echo GUI failed to start. Check the compiler runtime and build output.
    pause
    exit /b 1
)
exit /b 0
