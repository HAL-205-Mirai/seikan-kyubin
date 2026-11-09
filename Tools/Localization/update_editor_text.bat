@echo off
rem Gathers the editor-only Japanese text for the ship and score tuning assets and lists the entries
rem that still need a translation (the msgstr lines of Content\Localization\<Target>\ja\<Target>.po).
rem Usage: Tools\Localization\update_editor_text.bat
setlocal
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0update_editor_text.ps1"
set "RC=%ERRORLEVEL%"
call "%~dp0..\..\Plugins\FlightControl\Scripts\Windows\pause_if_double_clicked.bat"
exit /b %RC%
