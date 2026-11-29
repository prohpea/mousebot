@echo off
setlocal
cd /d "%~dp0"

echo ========================================
echo    MousebotCpp - 1-Click Release Build
echo ========================================
echo.

set "VCVARS="
if exist "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat" (
    set "VCVARS=C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat"
) else if exist "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" (
    set "VCVARS=C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat"
) else if exist "C:\Program Files\Microsoft Visual Studio\2022\Professional\VC\Auxiliary\Build\vcvars64.bat" (
    set "VCVARS=C:\Program Files\Microsoft Visual Studio\2022\Professional\VC\Auxiliary\Build\vcvars64.bat"
) else if exist "C:\Program Files\Microsoft Visual Studio\2022\Enterprise\VC\Auxiliary\Build\vcvars64.bat" (
    set "VCVARS=C:\Program Files\Microsoft Visual Studio\2022\Enterprise\VC\Auxiliary\Build\vcvars64.bat"
)

if not defined VCVARS (
    echo [ERROR] Visual Studio 2022 x64 BuildTools not found.
    pause
    exit /b 1
)

call "%VCVARS%"
if errorlevel 1 exit /b 1

set "CMAKE_EXE=cmake"
where cmake >nul 2>&1
if errorlevel 1 (
    if exist "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe" (
        set "CMAKE_EXE=C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"
    )
)

if not exist "cpp\build\CMakeCache.txt" (
    echo [*] Configuring CMake [VS 2022 x64]...
    "%CMAKE_EXE%" -S cpp -B cpp/build -G "Visual Studio 17 2022" -A x64
    if errorlevel 1 exit /b 1
)

echo [*] Building MousebotCpp and mousebot_tests [Release x64]...
"%CMAKE_EXE%" --build cpp/build --config Release --parallel
if errorlevel 1 exit /b 1

echo.
echo [*] Running unit and latency test suite...
cpp\build\Release\mousebot_tests.exe
if errorlevel 1 exit /b 1

echo.
echo [OK] Build and verification completed. Run "run.bat" to launch MousebotCpp.exe.
