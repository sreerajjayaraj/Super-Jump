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
set "VARFLAG="
set "NAME=SuperJump_DoubleJump"
if /i "%~1"=="keypress" (
    set "VARFLAG=/DKEYPRESS_VARIANT"
    set "NAME=SuperJump_Keypress"
)
if not exist "%~1\build\presets" mkdir "%~1\build\presets"
copy /y "%~1\%NAME%.ini.example" "%~1\build\presets\%NAME%.ini" >nul || exit /b 1
ml64 /nologo /c /Fo%1\build\MotionFixture.obj tests\MotionFixture.asm || exit /b 1
call :tests %1
if not "%errorlevel%"=="0" exit /b 1
cl %CFLAGS% /I%1\source %VARFLAG% /W3 tests\StandaloneParity.cpp /Fo:%1\build\Parity.obj /Fe:%1\build\Parity.exe /link %SJLINK% || exit /b 1
%1\build\Parity.exe "%~dp0%1\build\presets\%NAME%.ini"
if not "%errorlevel%"=="0" exit /b 1
for %%T in (ClassicMovementChainTests ClassicFreedomFlyerTests) do (
    cl /nologo /std:c++latest /O2 /EHsc /W4 /WX /DNOMINMAX tests\%%T.cpp /Fo:%1\build\%%T.obj /Fe:%1\build\%%T.exe
    if errorlevel 1 exit /b 1
    if not errorlevel 0 exit /b 1
    %1\build\%%T.exe
    if errorlevel 1 exit /b 1
    if not errorlevel 0 exit /b 1
)
exit /b 0

:tests
for %%T in (GuardTests DoubleJumpOverlap DoubleJumpStartupTests) do (
  cl %CFLAGS% /I%1\source /Ishared /W3 tests\%%T.cpp /Fo:%1\build\%%T.obj /Fe:%1\build\%%T.exe /link %SJLINK%
  if errorlevel 1 exit /b 1
  if not errorlevel 0 exit /b 1
  %1\build\%%T.exe
  if errorlevel 1 exit /b 1
  if not errorlevel 0 exit /b 1
)
if "%1"=="double-jump" (
  cl %CFLAGS% /Idouble-jump\source /W3 tests\DoubleJumpDelivery.cpp /Fo:double-jump\build\Delivery.obj /Fe:double-jump\build\Delivery.exe /link %SJLINK%
  if errorlevel 1 exit /b 1
  if not errorlevel 0 exit /b 1
  for %%S in (contact delivery stops edges) do (
    double-jump\build\Delivery.exe %%S
    if errorlevel 1 exit /b 1
    if not errorlevel 0 exit /b 1
  )
) else (
  cl %CFLAGS% /Ikeypress\source /W3 tests\KeypressPreview.cpp /Fo:keypress\build\Delivery.obj /Fe:keypress\build\Delivery.exe /link %SJLINK%
  if errorlevel 1 exit /b 1
  if not errorlevel 0 exit /b 1
  for %%S in (startup input delivery) do (
    keypress\build\Delivery.exe %%S "%~dp0%1\build\presets"
    if errorlevel 1 exit /b 1
    if not errorlevel 0 exit /b 1
  )
)
cl %CFLAGS% %VARFLAG% /W3 shared\Menu60Integration.cpp /Fo:%1\build\Menu60Integration.obj /Fe:%1\build\Menu60Integration.exe %1\build\MotionFixture.obj /link %SJLINK%
if errorlevel 1 exit /b 1
if not errorlevel 0 exit /b 1
%1\build\Menu60Integration.exe
if errorlevel 1 exit /b 1
if not errorlevel 0 exit /b 1
for %%T in (SuperJumpContextGuardTests SuperJumpBossGuardTests SuperJumpInputPolicyTests SuperJumpGameDoubleJumpPolicyTests SuperJumpAxiomGuardPolicyTests SuperJumpXInputProviderPolicyTests SuperJumpTraversalGuardTests) do (
  cl %CFLAGS% /W4 /WX %1\tests\%%T.cpp /Fo:%1\build\%%T.obj /Fe:%1\build\%%T.exe
  if errorlevel 1 exit /b 1
  if not errorlevel 0 exit /b 1
  %1\build\%%T.exe
  if errorlevel 1 exit /b 1
  if not errorlevel 0 exit /b 1
)
if "%~1"=="double-jump" (
  cl %CFLAGS% /W3 double-jump\tests\SourceProcessGuardTests.cpp /Fo:double-jump\build\SourceProcessGuardTests.obj /Fe:double-jump\build\SourceProcessGuardTests.exe /link %SJLINK%
  if errorlevel 1 exit /b 1
  if not errorlevel 0 exit /b 1
  double-jump\build\SourceProcessGuardTests.exe
  if errorlevel 1 exit /b 1
  if not errorlevel 0 exit /b 1
)
if "%~1"=="keypress" (
  cl %CFLAGS% /W3 keypress\tests\KeypressIniTests.cpp /Fo:keypress\build\KeypressIniTests.obj /Fe:keypress\build\KeypressIniTests.exe /link %SJLINK%
  if errorlevel 1 exit /b 1
  if not errorlevel 0 exit /b 1
  keypress\build\KeypressIniTests.exe "%~dp0keypress\build\ini-fixture" "%~dp0%1\build\presets\SuperJump_Keypress.ini"
  if errorlevel 1 exit /b 1
  if not errorlevel 0 exit /b 1
)
exit /b 0

:env
if not exist "%VSDEVCMD%" (
    echo Open an x64 Native Tools Command Prompt or set VSDEVCMD to your VsDevCmd.bat.
    exit /b 2
)
call "%VSDEVCMD%" -arch=x64 -host_arch=x64 >nul
exit /b %errorlevel%
