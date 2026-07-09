@echo off
title SSH Guardian - Find Max Capacity
cd /d "%~dp0"

set "PY=C:\Users\Administrator\.cache\codex-runtimes\codex-primary-runtime\dependencies\python\python.exe"
set "PYTHONPATH=%CD%\work\pydeps"
set "PATH=C:\msys64\ucrt64\bin;%PATH%"

echo ========================================
echo SSH Guardian Max Capacity Search
echo ========================================
echo.
echo Before running this test:
echo   Stop 01_start_demo.bat if it is running.
echo   Or run 00_stop_demo_processes.bat first.
echo.
echo Default search:
echo   1000, 1250, 1500 ... up to 3000
echo   Stop at the first failed round.
echo.
echo Output files:
echo   work\capacity\result-N.json
echo   work\capacity\resources-N.json
echo   work\capacity\max-capacity-summary.json
echo.

"%PY%" ".\tools\max_capacity_test.py" --start 1000 --step 250 --max 3000 --parallel 75 --proxy ".\work\real-build\ssh-guardian.exe"

echo.
echo exit code: %ERRORLEVEL%
echo.
pause
