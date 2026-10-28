@echo off
rem Runs the FlightControl automation tests headless against the compiled editor module and prints each test.
rem Usage: Scripts\run_tests.bat [TestFilter]   (default: FlightControl; Windows counterpart of run_tests.sh)
setlocal
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0Windows\run_tests.ps1" %*
set "RC=%ERRORLEVEL%"
call "%~dp0Windows\pause_if_double_clicked.bat"
exit /b %RC%
