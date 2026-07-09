@echo off
title SSH Guardian - Check Status

echo ========================================
echo SSH Guardian Status Check
echo ========================================
echo.

echo [1] ssh-guardian.exe process
tasklist /FI "IMAGENAME eq ssh-guardian.exe"
echo.

echo [2] python.exe process
tasklist /FI "IMAGENAME eq python.exe"
echo.

echo [3] Listening ports: 2200 2222 8080 9000
netstat -ano | findstr ":2200 :2222 :8080 :9000"
echo.

pause
