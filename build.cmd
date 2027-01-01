@echo off
setlocal
cd /d "%~dp0"
if not defined FTLC set "FTLC=ftlc.exe"
set "FLAGS=-std=c23 -march=x86-64 -Wall -Wextra"
set "COMMON=tools/disc.c tools/iso.c"
if /i "%~1"=="editor" goto editor
if /i "%~1"=="save-test" goto save_test
if /i "%~1"=="compare" goto compare
if /i "%~1"=="field-test" goto field_test
"%FTLC%" %FLAGS% -o tod2.exe tools/main.c tools/patch.c %COMMON%
if errorlevel 1 exit /b 1
if /i "%~1"=="field-debug" goto field_debug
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

:field_test
"%FTLC%" %FLAGS% -o tools/field_test.exe tools/field_test.c tools/patch.c %COMMON%
if errorlevel 1 exit /b 1
tools\field_test.exe %2 %3
exit /b %errorlevel%

:field_debug
tod2.exe %*
if errorlevel 1 exit /b 1
goto field_test

:editor
"%FTLC%" %FLAGS% -o tod2-save.exe tools/save_main.c tools/save.c tools/save_gui.c
exit /b %errorlevel%

:save_test
"%FTLC%" %FLAGS% -o tools/save_test.exe tools/save_test.c tools/save.c %COMMON%
if errorlevel 1 exit /b 1
tools\save_test.exe %2 %3
exit /b %errorlevel%
