@echo off
rem Runs one editor Python script in a fresh editor window and prints its failed checks, then OK or NOT OK.
rem Usage: Scripts\run_editor_script.bat <script.py> <result json, relative to Saved\> [timeout seconds]
rem Windows counterpart of run_editor_script.sh.
setlocal
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0Windows\run_editor_script.ps1" %*
set "RC=%ERRORLEVEL%"
call "%~dp0Windows\pause_if_double_clicked.bat"
exit /b %RC%
