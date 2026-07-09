@echo off
title SSH Guardian - Open Dashboard

echo Opening dashboard...
start "" "http://127.0.0.1:8080/?token=e2e-admin-token"

echo.
echo If the page cannot open, run 01_start_demo.bat first.
echo.
pause
