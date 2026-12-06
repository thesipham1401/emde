@echo off
rem Thu thap gia dinh ky. Dang ky voi Windows Task Scheduler, chu ky 6 gio:
rem   schtasks /create /tn "pricetrack" /tr "d:\Embedded\storedata\run-fetch.cmd" /sc hourly /mo 6 /f
cd /d "%~dp0"
if not exist "data" mkdir "data"
echo. >> "data\fetch.log"
echo ===== %DATE% %TIME% ===== >> "data\fetch.log"
python -m pricetrack fetch >> "data\fetch.log" 2>&1
