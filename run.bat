@echo off

echo ===============================
echo Compiling Log Analyzer
echo ===============================

gcc main_windows.c log_processor.c hash_table.c -o log_analyzer.exe

if %errorlevel% neq 0 (
    echo Compilation failed
    pause
    exit /b
)

echo.
echo ===============================
echo Running Program
echo ===============================

log_analyzer.exe

echo.
pause