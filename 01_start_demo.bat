@echo off
title SSH Guardian - Start Demo
cd /d "%~dp0"

set "PY=C:\Users\Administrator\.cache\codex-runtimes\codex-primary-runtime\dependencies\python\python.exe"
set "PYTHONPATH=%CD%\work\pydeps"
set "PATH=C:\msys64\ucrt64\bin;%PATH%"

echo ========================================
echo SSH Guardian Demo Environment
echo ========================================
echo.
echo Dashboard:
echo   http://127.0.0.1:8080/?token=e2e-admin-token
echo.
echo SSH:
echo   Host: 127.0.0.1
echo   Port: 2222
echo   User: tester@dev
echo   Password: client-demo
echo.
echo Keep this window open. Press Ctrl+C to stop after demo.
echo.

"%PY%" ".\tools\demo_lab.py" --proxy ".\work\real-build\ssh-guardian.exe"

echo.
echo Demo process exited.
pause
