@echo off
setlocal

rem ============================================================
rem  Reverend Engine - one-command build (Windows / MSYS2 ucrt64)
rem
rem  Usage:
rem    build.bat                  configure (if needed) + build
rem    build.bat run              build, then launch True 3D Witness TPP
rem    build.bat witness          build, then launch Dusk Proof Slice
rem    build.bat smoke            build, then run smoke test
rem    build.bat capture          build, then render 3D TPP screenshots
rem    build.bat soak [N]         build, then run multi-day soak (default 15)
rem    build.bat probe-camind     build, then run Probe 9 (camera independence)
rem    build.bat test-proof-slice build, then run ProofHall slice self-test
rem    build.bat probe-witness    build, then run Witness 3D probes (1-8 & 10)
rem    build.bat clean            remove build/ and rebuild from scratch
rem
rem  Toolchain: MSYS2 ucrt64 GCC 16.2 + CMake 4.5.2 + Ninja 1.13.2 + raylib 6.2
rem ============================================================

set "MSYS2_DIR=C:\msys64\ucrt64"
set "PATH=%MSYS2_DIR%\bin;%PATH%"
set "ROOT=%~dp0"

if not exist "%MSYS2_DIR%\bin\g++.exe" (
    echo [ERROR] MSYS2 ucrt64 toolchain not found at %MSYS2_DIR%.
    echo         Install it from https://www.msys2.org/ and run:
    echo         pacman -S mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-cmake mingw-w64-ucrt-x86_64-ninja mingw-w64-ucrt-x86_64-raylib
    exit /b 1
)

if "%~1"=="clean" (
    if exist "%ROOT%build" rmdir /s /q "%ROOT%build"
    echo [INFO] Clean: removed build directory.
)

if not exist "%ROOT%build\build.ninja" (
    echo [INFO] Configuring with CMake + Ninja...
    cmake -S "%ROOT%." -B "%ROOT%build" -G Ninja ^
        -DCMAKE_BUILD_TYPE=RelWithDebInfo ^
        -DCMAKE_CXX_COMPILER="%MSYS2_DIR%\bin\g++.exe" ^
        -DCMAKE_PREFIX_PATH="%MSYS2_DIR%"
    if errorlevel 1 (
        echo [ERROR] CMake configure failed.
        exit /b 1
    )
)

cmake --build "%ROOT%build"
if errorlevel 1 (
    echo [ERROR] Build failed.
    exit /b 1
)

set "EXE=%ROOT%build\reverend_engine.exe"
echo.
echo [OK] Build succeeded: %EXE%

if "%~1"=="run" (
    pushd "%ROOT%build"
    "%EXE%"
    popd
    exit /b %ERRORLEVEL%
)
if "%~1"=="smoke" (
    pushd "%ROOT%build"
    "%EXE%" --smoke
    set "CODE=%ERRORLEVEL%"
    popd
    exit /b %CODE%
)
if "%~1"=="capture" (
    if not exist "%ROOT%build\captures" mkdir "%ROOT%build\captures"
    pushd "%ROOT%build"
    "%EXE%" --capture "%ROOT%build\captures"
    set "CODE=%ERRORLEVEL%"
    popd
    exit /b %CODE%
)
if "%~1"=="soak" (
    pushd "%ROOT%build"
    if "%~2"=="" (
        "%EXE%" --soak
    ) else (
        "%EXE%" --soak %~2
    )
    set "CODE=%ERRORLEVEL%"
    popd
    exit /b %CODE%
)
if "%~1"=="probe-camind" (
    pushd "%ROOT%build"
    "%EXE%" --probe-camera-independence
    if errorlevel 1 (
        popd
        exit /b 1
    )
    popd
    exit /b 0
)
if "%~1"=="test-proof-slice" (
    pushd "%ROOT%build"
    "%EXE%" --test-proof-slice
    if errorlevel 1 (
        popd
        exit /b 1
    )
    popd
    exit /b 0
)
if "%~1"=="witness" (
    pushd "%ROOT%build"
    "%EXE%" --witness-slice
    if errorlevel 1 (
        popd
        exit /b 1
    )
    popd
    exit /b 0
)
if "%~1"=="probe-witness" (
    pushd "%ROOT%build"
    "%EXE%" --probe-witness
    if errorlevel 1 (
        popd
        exit /b 1
    )
    popd
    exit /b 0
)

endlocal
