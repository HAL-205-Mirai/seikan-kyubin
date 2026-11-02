@echo off
rem Builds the project's editor target (named after the .uproject: SeikanKyubinEditor).
rem Close this project's Unreal Editor first: it locks the module DLL.
rem Usage: Scripts\build_editor.bat      (logic in Windows\build_editor.ps1)
setlocal
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0Windows\build_editor.ps1" %*
set "RC=%ERRORLEVEL%"
call "%~dp0Windows\pause_if_double_clicked.bat"
exit /b %RC%
