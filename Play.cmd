@echo off
setlocal
if not exist "%~dp0Game\soh.exe" (
    echo Run Setup.cmd first. See START-HERE.txt.
    pause
    exit /b 1
)
pushd "%~dp0Game"
start "" "%~dp0Game\soh.exe"
popd
