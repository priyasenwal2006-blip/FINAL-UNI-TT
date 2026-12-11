@echo off
title Graphic Era University - Academic Timetable Management System
echo =======================================================
echo    Graphic Era Deemed to be University, Dehradun
echo    Academic Timetable Management Portal
echo =======================================================
echo.

where node >nul 2>nul
if %ERRORLEVEL% equ 0 (
    echo Starting Graphic Era Timetable Server on port 5000...
    start http://localhost:5000
    if exist "%~dp0backend\server.js" (
        cd /d "%~dp0backend"
        node server.js
    ) else (
        cd /d "%~dp0UNI tt Planner -18NOV\UNI tt Planner -18NOV\backend"
        node server.js
    )
) else (
    if exist "%~dp0timetable.exe" (
        echo Opening Graphic Era Timetable Portal on port 8080...
        start http://localhost:8080
        "%~dp0timetable.exe" --server 8080
    ) else if exist "%~dp0UNI tt Planner -18NOV\UNI tt Planner -18NOV\timetable.exe" (
        echo Opening Graphic Era Timetable Portal on port 8080...
        start http://localhost:8080
        "%~dp0UNI tt Planner -18NOV\UNI tt Planner -18NOV\timetable.exe" --server 8080
    ) else (
        echo Opening Graphic Era Timetable Web Application in your browser...
        start "" "%~dp0index.html"
    )
)

pause
