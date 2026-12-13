@echo off
title Speaking trainer
cd /d "%~dp0"
where node >nul 2>nul || (echo Node.js is needed: https://nodejs.org & pause & exit /b 1)
node server.mjs
if errorlevel 1 pause
