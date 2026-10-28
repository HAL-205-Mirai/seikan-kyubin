@echo off
rem Builds the unrealprojEditor target. Close this project's Unreal Editor first: it locks the module DLL.
rem Usage: Scripts\build_editor.bat      (Windows counterpart of build_editor.sh; logic in Windows\build_editor.ps1)
setlocal
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0Windows\build_editor.ps1" %*
set "RC=%ERRORLEVEL%"
call "%~dp0Windows\pause_if_double_clicked.bat"
exit /b %RC%
