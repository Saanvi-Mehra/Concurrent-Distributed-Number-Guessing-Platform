@echo off
setlocal enabledelayedexpansion

echo Launching 8 prisoner clients...

for /l %%i in (1,1,8) do (
    start "" "Prisoner_1.exe"
    timeout /nobreak /t 1 >nul
)

echo All 8 clients launched!
pause