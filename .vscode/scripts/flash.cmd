@echo off
setlocal EnableExtensions
rem ===========================================================================
rem  flash.cmd - program MSPM0G3507 over SWD with SEGGER J-Link Commander
rem
rem  Usage:
rem    flash.cmd [workspace] [jlink.exe] [options]
rem
rem  Options:
rem    -Probe          connect to the target only (connection diagnostics)
rem    -Erase          mass erase the device only (no download)
rem    -SN:<serial>    select a probe by serial number
rem    -Speed:<kHz>    SWD clock in kHz (default 500, auto-retry at 100)
rem    -Reset:<0..3>   RSetType: 0=normal 1=core 2=reset pin (default 2)
rem
rem  Exit codes: 0=ok 1=connect/program failed 2=bad argument 3=missing tool
rem ===========================================================================

set "WORKSPACE="
set "JLINK="
set "MODE=flash"
set "SPEED=500"
set "RSET=2"
set "SN="
set "ARG="
set "RC=0"
set "RETRIED=0"

:parse_args
if "%~1"=="" goto args_done
set "ARG=%~1"
if /i "%ARG%"=="-probe" goto arg_probe
if /i "%ARG%"=="-erase" goto arg_erase
if /i "%ARG%"=="-flash" goto arg_flash
if /i "%ARG:~0,4%"=="-SN:" goto arg_sn
if /i "%ARG:~0,7%"=="-SPEED:" goto arg_speed
if /i "%ARG:~0,7%"=="-RESET:" goto arg_reset
if not defined WORKSPACE goto arg_workspace
if not defined JLINK goto arg_jlink
echo [ERROR] Unknown argument: %ARG%
exit /b 2

:arg_probe
set "MODE=probe" & shift & goto parse_args
:arg_erase
set "MODE=erase" & shift & goto parse_args
:arg_flash
set "MODE=flash" & shift & goto parse_args
:arg_sn
set "SN=%ARG:~4%" & shift & goto parse_args
:arg_speed
set "SPEED=%ARG:~7%" & shift & goto parse_args
:arg_reset
set "RSET=%ARG:~7%" & shift & goto parse_args
:arg_workspace
set "WORKSPACE=%ARG%" & shift & goto parse_args
:arg_jlink
set "JLINK=%ARG%" & shift & goto parse_args

:args_done
if not defined WORKSPACE set "WORKSPACE=%~dp0..\.."
pushd "%WORKSPACE%" >nul 2>&1
if errorlevel 1 (
    echo [ERROR] Workspace directory not found: "%WORKSPACE%"
    exit /b 3
)
set "WORKSPACE=%CD%"
popd
set "BUILD=%WORKSPACE%\build"

rem --- locate J-Link Commander when it was not passed in ---------------------
if not defined JLINK if defined JLINK_EXE set "JLINK=%JLINK_EXE%"
if not defined JLINK if defined JLINK_ROOT if exist "%JLINK_ROOT%\JLink.exe" set "JLINK=%JLINK_ROOT%\JLink.exe"
if not defined JLINK for /d %%D in ("%ProgramFiles%\SEGGER\JLink_V*") do if exist "%%~D\JLink.exe" set "JLINK=%%~D\JLink.exe"
if not defined JLINK if exist "C:\Program Files\SEGGER\JLink_V966\JLink.exe" set "JLINK=C:\Program Files\SEGGER\JLink_V966\JLink.exe"

if not exist "%JLINK%" (
    echo [ERROR] J-Link Commander not found: "%JLINK%"
    echo         Pass it as the 2nd argument, or set JLINK_EXE / JLINK_ROOT.
    exit /b 3
)

if not exist "%BUILD%" (
    echo [ERROR] Build directory not found: "%BUILD%"
    echo         Run the Build task first, then flash again.
    exit /b 3
)

rem --- pick the firmware image ----------------------------------------------
set "FW="
if /i "%MODE%"=="probe" goto fw_ready
if /i "%MODE%"=="erase" goto fw_ready
if exist "%BUILD%\MSPM0.hex" set "FW=%BUILD%\MSPM0.hex"
if not defined FW for %%F in ("%BUILD%\*.hex") do if exist "%%~fF" set "FW=%%~fF"
if not defined FW if exist "%BUILD%\MSPM0.bin" set "FW=%BUILD%\MSPM0.bin"
if not defined FW (
    echo [ERROR] No firmware image found in "%BUILD%"
    echo         Expected MSPM0.hex / MSPM0.bin. Run the Build task first.
    exit /b 3
)
:fw_ready

rem --- generate the J-Link Commander script ---------------------------------
:emit_script
set "SCRIPT=%BUILD%\flash-jlink.jlink"
set "LOG=%BUILD%\flash-jlink.log"

> "%SCRIPT%" echo device MSPM0G3507
>> "%SCRIPT%" echo si SWD
>> "%SCRIPT%" echo speed %SPEED%
>> "%SCRIPT%" echo RSetType %RSET%
if /i "%MODE%"=="flash" goto emit_flash
if /i "%MODE%"=="erase" goto emit_erase
goto emit_tail

:emit_flash
>> "%SCRIPT%" echo loadfile "%FW:\=/%"
>> "%SCRIPT%" echo r
>> "%SCRIPT%" echo g
goto emit_tail

:emit_erase
>> "%SCRIPT%" echo erase
:emit_tail
>> "%SCRIPT%" echo exit

rem --- run ------------------------------------------------------------------
echo.
echo [INFO] Mode     : %MODE%  (SWD %SPEED% kHz, RSetType %RSET%)
if defined FW echo [INFO] Firmware : "%FW%"
echo [INFO] J-Link   : "%JLINK%"
echo [INFO] Script   : "%SCRIPT%"
echo.

set "SNARG="
if defined SN set "SNARG=-SelectEmuBySN %SN%"

:run_jlink
"%JLINK%" -NoGui 1 -ExitOnError 1 %SNARG% -CommanderScript "%SCRIPT%" > "%LOG%" 2>&1
set "RC=%ERRORLEVEL%"
type "%LOG%"
echo.

if "%RC%"=="0" goto run_ok
if "%RETRIED%"=="0" goto retry_slow
if "%RETRIED%"=="1" goto wake_target
goto flash_failed

:retry_slow
echo [WARN] Connection failed at %SPEED% kHz. Retrying once at 100 kHz ...
echo        (a slow clock is often required for the first attach on MSPM0)
echo.
set "RETRIED=1"
set "SPEED=100"
goto emit_script

:wake_target
echo [WARN] Still no DAP at 100 kHz. Trying a generic Cortex-M0 attach to wake it ...
set "WAKE=%BUILD%\flash-wake.jlink"
> "%WAKE%" echo device Cortex-M0
>> "%WAKE%" echo si SWD
>> "%WAKE%" echo speed 100
>> "%WAKE%" echo connect
>> "%WAKE%" echo exit
"%JLINK%" -NoGui 1 -ExitOnError 0 %SNARG% -CommanderScript "%WAKE%" > "%LOG%.wake" 2>&1
type "%LOG%.wake"
echo.
echo [INFO] Wake-up attempt done. Retrying MSPM0 attach at 100 kHz ...
echo.
set "RETRIED=2"
set "SPEED=100"
goto emit_script

:run_ok
if /i "%MODE%"=="probe" echo [OK] Target connected.
if /i "%MODE%"=="erase" echo [OK] Mass erase finished.
if /i "%MODE%"=="flash" echo [OK] Programmed and started: "%FW%"
if not "%RETRIED%"=="0" echo [NOTE] Link needed a slow/wake-up retry - this probe is marginal on MSPM0.
endlocal & exit /b 0

:flash_failed
echo [FAILED] J-Link exited with code %RC%. Log: "%LOG%"
echo.
echo   The probe could not open the MSPM0 debug port (DAP). Check, in order:
echo.
echo   1. Wiring: 3V3 (VTref), GND, SWDIO (PA19), SWCLK (PA20), NRST.
echo      VTref reads 3.3 V, so power is present - verify SWDIO/SWCLK are not
echo      swapped and that the 10-pin cable pin 1 matches the board pin 1.
echo   2. A second debugger on the same SWD bus (on-board XDS110 / DAPLink)
echo      always breaks DAP init. Remove the isolation jumpers or the other
echo      probe before flashing.
echo   3. NRST must be wired for connect-under-reset. If a previous image
echo      disabled SWD or the core sits in a low-power state, hold the board
echo      reset, start the flash, then release reset.
echo   4. 100 kHz and a generic Cortex-M0 wake-up were tried automatically.
echo      Power-cycle the board, hold NRST low, start the flash, release NRST.
echo   5. This J-Link reports firmware from 2012 (J-Link OB STM32, HW V7.00).
echo      It works here, but is marginal - prefer a current probe if you have one.
endlocal & exit /b 1
