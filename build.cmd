@echo off
setlocal
cd /d "%~dp0"
if not defined FTLC set "FTLC=ftlc.exe"
set "FLAGS=-std=c23 -march=x86-64 -Wall -Wextra"
set "COMMON=tools/disc.c tools/iso.c"
if /i "%~1"=="compare" goto compare
"%FTLC%" %FLAGS% -o tod2.exe tools/main.c tools/patch.c %COMMON%
if errorlevel 1 exit /b 1
"%FTLC%" %FLAGS% -o tools/test.exe tools/test.c tools/patch.c %COMMON%
if errorlevel 1 exit /b 1
tod2.exe %*
if errorlevel 1 exit /b 1
tools\test.exe %*
exit /b %errorlevel%

:compare
"%FTLC%" %FLAGS% -o tools/compare.exe tools/compare.c %COMMON%
if errorlevel 1 exit /b 1
tools\compare.exe %2
exit /b %errorlevel%
