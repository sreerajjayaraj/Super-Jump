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
if not "%~1"=="double-jump" if not "%~1"=="keypress" exit /b 2
if not exist "%~1\build" mkdir "%~1\build"
call BuildDependencies.cmd
if not "%errorlevel%"=="0" exit /b 1
set "DEPBUILD=build\dependencies"
set SJLINK=%DEPBUILD%\deps\safetyhook\safetyhook.lib %DEPBUILD%\_deps\zydis-build\Zydis.lib %DEPBUILD%\_deps\zydis-build\zycore\Zycore.lib user32.lib
set CFLAGS=/nologo /std:c++latest /O2 /EHsc /MD /DNOMINMAX /Ithird-palm\reference\P26\deps\safetyhook\include
if /i "%~1"=="double-jump" call :release double-jump SuperJump_DoubleJump.asi release
if /i "%~1"=="keypress" call :release keypress SuperJump_Keypress.asi release
exit /b %errorlevel%

:release
if not exist "%1\%3" mkdir "%1\%3"
rc /nologo /fo %1\build\SuperJump-%3.res %1\source\SuperJump.rc
if errorlevel 1 exit /b 1
if not errorlevel 0 exit /b 1
cl %CFLAGS% /W4 /WX /GL /LD /Fo:%1\build\SuperJump-%3.obj %1\source\SuperJump.cpp %1\build\SuperJump-%3.res /link /LTCG /Brepro /OUT:%1\%3\%2 /IMPLIB:%1\build\SuperJump-%3.lib %SJLINK%
if errorlevel 1 exit /b 1
if not errorlevel 0 exit /b 1
node %1\tools\verify-tls-directory.js %1\%3\%2
exit /b %errorlevel%


:env
if not exist "%VSDEVCMD%" (
    echo Open an x64 Native Tools Command Prompt or set VSDEVCMD to your VsDevCmd.bat.
    exit /b 2
)
call "%VSDEVCMD%" -arch=x64 -host_arch=x64 >nul
exit /b %errorlevel%
