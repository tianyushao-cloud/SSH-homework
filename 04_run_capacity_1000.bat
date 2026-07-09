@echo off
title SSH Guardian - 1000 Capacity Test
cd /d "%~dp0"

set "PY=C:\Users\Administrator\.cache\codex-runtimes\codex-primary-runtime\dependencies\python\python.exe"
set "PYTHONPATH=%CD%\work\pydeps"
set "PATH=C:\msys64\ucrt64\bin;%PATH%"

echo ========================================
echo SSH Guardian 1000 Connection Test
echo ========================================
echo.
echo Before running this test:
echo   Stop 01_start_demo.bat if it is running.
echo   Or run 00_stop_demo_processes.bat first.
echo   This test may take 5 to 6 minutes.
echo.
echo Dashboard during test:
echo   http://127.0.0.1:8080/?token=e2e-admin-token
echo.

"%PY%" ".\tools\capacity_test.py" -n 1000 --parallel 75 --proxy ".\work\real-build\ssh-guardian.exe"

echo.
echo exit code: %ERRORLEVEL%
echo.
echo Success means:
echo   requested = 1000
echo   connected = 1000
echo   failed = 0
echo   result = PASS
echo.
echo Result file:
echo   work\capacity\result-1000.json
echo.
pause
