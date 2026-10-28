@echo off
rem Keeps the window open when a runner was double-clicked in Explorer, which starts cmd.exe /c ""<path>" ".
rem Runs from a command prompt or another script do not pause; set NO_PAUSE=1 to never pause.
if defined NO_PAUSE exit /b 0
setlocal EnableDelayedExpansion
set "LINE=!CMDCMDLINE:"=#!"
if /i not "!LINE:/c ##=!"=="!LINE!" (
    echo.
    pause
)
exit /b 0
