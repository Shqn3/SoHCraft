@echo off
setlocal
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0tools\setup.ps1" %*
set "setupResult=%ERRORLEVEL%"
if not "%setupResult%"=="0" echo Setup did not finish. Read the error above and START-HERE.txt, then rerun Setup.cmd.
pause
exit /b %setupResult%
