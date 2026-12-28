@echo off
setlocal
cd /d "%~dp0"

set "APP_EXE=cpp\build\Release\MousebotCpp.exe"
if not exist "%APP_EXE%" (
    echo [ERROR] "%APP_EXE%" not found.
    echo Please build first with:
    echo   cmake -S cpp -B cpp/build -G "Visual Studio 17 2022" -A x64
    echo   cmake --build cpp/build --config Release --parallel
    pause
    exit /b 1
)

start "" "%APP_EXE%"
