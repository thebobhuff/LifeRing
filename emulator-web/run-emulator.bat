@echo off
setlocal
cd /d "%~dp0"
where powershell >nul 2>&1
if errorlevel 1 goto python
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0serve.ps1"
if %ERRORLEVEL%==2 goto python
exit /b %ERRORLEVEL%

:python
echo PowerShell could not listen. Trying Python...
where py >nul 2>&1 && (
    py -3 "%~dp0serve.py"
    exit /b %ERRORLEVEL%
)
where python >nul 2>&1 && (
    python "%~dp0serve.py"
    exit /b %ERRORLEVEL%
)
echo Could not start a server. PowerShell failed and Python was not found.
pause
exit /b 1
