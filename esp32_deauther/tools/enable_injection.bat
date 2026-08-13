@echo off
REM ESP32 Deauther (Education Build) - one-time Arduino IDE setup (Windows)
REM
REM Adds one linker flag to the ESP32 platform so the firmware will link.
REM Without it the build stops with:
REM     multiple definition of `ieee80211_raw_frame_sanity_check'
REM See tools\enable_injection.sh for the full explanation.
REM
REM Usage:  enable_injection.bat          apply
REM         enable_injection.bat --undo   remove

setlocal enabledelayedexpansion

set "PLATFORM_ROOT=%LOCALAPPDATA%\Arduino15\packages\esp32\hardware\esp32"

if not exist "%PLATFORM_ROOT%" (
    echo ESP32 board support not found at:
    echo   %PLATFORM_ROOT%
    echo.
    echo Install it first: Arduino IDE -^> Boards Manager -^> "esp32 by Espressif"
    exit /b 1
)

set FOUND=0

for /d %%D in ("%PLATFORM_ROOT%\*") do (
    if exist "%%D\platform.txt" (
        set FOUND=1
        if "%~1"=="--undo" (
            if exist "%%D\platform.local.txt" (
                del "%%D\platform.local.txt"
                echo removed  %%~nxD
            )
        ) else (
            > "%%D\platform.local.txt" echo # Added by esp32_deauther\tools\enable_injection.bat
            >> "%%D\platform.local.txt" echo # Allows raw80211.cpp to override the SDK's frame sanity check.
            >> "%%D\platform.local.txt" echo compiler.c.elf.extra_flags=-Wl,-zmuldefs
            echo patched  %%~nxD
        )
    )
)

if "%FOUND%"=="0" (
    echo No ESP32 platform versions found under %PLATFORM_ROOT%
    exit /b 1
)

echo.
if "%~1"=="--undo" (
    echo Done. The sketch will no longer link until you re-apply this.
) else (
    echo Done. Restart the Arduino IDE, then compile the sketch.
)

endlocal
