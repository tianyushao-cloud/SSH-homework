@echo off
title SSH Guardian - E2E Test
cd /d "%~dp0"

set "PY=C:\Users\Administrator\.cache\codex-runtimes\codex-primary-runtime\dependencies\python\python.exe"
set "PYTHONPATH=%CD%\work\pydeps"
set "PATH=C:\msys64\ucrt64\bin;%PATH%"

echo ========================================
echo SSH Guardian End-to-End Test
echo ========================================
echo.
echo This test checks:
echo   allow command
echo   warn command
echo   deny command
echo   admin session API
echo.
echo Important:
echo   Do not run this while 01_start_demo.bat is still running.
echo   If ports are occupied, run 00_stop_demo_processes.bat first.
echo.

"%PY%" ".\tools\e2e_test.py" --proxy ".\work\real-build\ssh-guardian.exe"

echo.
echo exit code: %ERRORLEVEL%
echo.
echo Success means: result is PASS and exit code is 0.
echo.
pause
