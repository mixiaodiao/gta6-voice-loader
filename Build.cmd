@echo off
cd /d "%~dp0"
set "PATH=%CD%\deps\node;%PATH%"
node build-request-voice.cjs
if errorlevel 1 exit /b 1
echo Build completed. See build\request.
