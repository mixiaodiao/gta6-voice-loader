@echo off
cd /d "%~dp0"
set "PATH=%CD%\deps\node;%PATH%"
node build-opus.cjs host
if errorlevel 1 exit /b 1
node make-pack.cjs
