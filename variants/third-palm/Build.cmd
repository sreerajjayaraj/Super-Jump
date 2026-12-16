@echo off
setlocal
cd /d "%~dp0"
if not defined VSCMD_VER (
    if not defined VSDEVCMD set "VSDEVCMD=C:\Program Files\Microsoft Visual Studio\18\Community\Common7\Tools\VsDevCmd.bat"
    call :env
    if errorlevel 1 exit /b 1
)
if /i not "%VSCMD_ARG_TGT_ARCH%"=="x64" (
    echo Use an x64 Native Tools Command Prompt for Visual Studio.
    exit /b 2
)
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_TRY_COMPILE_CONFIGURATION=Release -DCMAKE_MSVC_DEBUG_INFORMATION_FORMAT=Embedded "-DCMAKE_CXX_FLAGS_DEBUG=/Z7" -DBUILD_TESTING=ON
if errorlevel 1 exit /b 1
cmake --build build -j 6
if errorlevel 1 exit /b 1
ctest --test-dir build --output-on-failure
exit /b %errorlevel%

:env
if not exist "%VSDEVCMD%" (
    echo Open an x64 Native Tools Command Prompt or set VSDEVCMD to your VsDevCmd.bat.
    exit /b 2
)
call "%VSDEVCMD%" -arch=x64 -host_arch=x64 >nul
exit /b %errorlevel%
