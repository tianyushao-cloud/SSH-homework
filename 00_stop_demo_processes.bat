@echo off
title SSH Guardian - Stop Demo Processes

echo ========================================
echo Stop SSH Guardian Demo Processes
echo ========================================
echo.
echo This script will stop processes listening on these ports:
echo   2200  2222  8080  9000
echo.
echo Use this before running:
echo   03_run_e2e_test.bat
echo   04_run_capacity_1000.bat
echo.

set /p CONFIRM=Continue? Type Y and press Enter: 
if /I not "%CONFIRM%"=="Y" (
  echo Cancelled.
  pause
  exit /b 0
)

for %%P in (2200 2222 8080 9000) do (
  for /f "tokens=5" %%A in ('netstat -ano ^| findstr ":%%P " ^| findstr "LISTENING"') do (
    echo Killing PID %%A on port %%P
    taskkill /PID %%A /F
  )
)

echo.
echo Current status:
netstat -ano | findstr ":2200 :2222 :8080 :9000"
echo.
echo If nothing is shown above, the demo ports are free.
echo.
pause
