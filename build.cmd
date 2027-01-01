@echo off
setlocal
cd /d "%~dp0"
if not defined FTLC set "FTLC=ftlc.exe"
set "FLAGS=-std=c23 -march=x86-64 -Wall -Wextra"
set "COMMON=tools/disc.c tools/iso.c"
set "EDITOR_SRC=tools/save.c tools/save_advanced.c"
if exist tools\retail.inc set "FLAGS=%FLAGS% -DTOD_CATALOG"
if /i "%~1"=="editor" goto editor
if /i "%~1"=="save-test" goto save_test
if /i "%~1"=="compare" goto compare
if /i "%~1"=="field-test" goto field_test
if /i "%~1"=="image" goto image
if /i "%~1"=="release" goto release
"%FTLC%" %FLAGS% -o tod2.exe tools/main.c tools/patch.c %COMMON%
if errorlevel 1 exit /b 1
if /i "%~1"=="field-debug" goto field_debug
"%FTLC%" %FLAGS% -o tools/test.exe tools/test.c tools/patch.c %COMMON%
if errorlevel 1 exit /b 1
tod2.exe %*
if errorlevel 1 exit /b 1
tools\test.exe %*
exit /b %errorlevel%

:image
"%FTLC%" %FLAGS% -o tools/image.exe tools/image.c tools/pack.c tools/patch.c %COMMON%
if errorlevel 1 exit /b 1
tools\image.exe %2 %3 %4 %5
exit /b %errorlevel%

:release
if "%~2"=="" goto release_usage
if "%~3"=="" goto release_usage
if not defined XDELTA3 set "XDELTA3=xdelta3.exe"
"%XDELTA3%" -V 2>&1 | findstr /b /l /c:"Xdelta version 3.3.0," >nul
if errorlevel 1 (
    echo Set XDELTA3 to xdelta3 3.3.0.
    exit /b 1
)
set "SOURCE=%~f2"
set "OUT=%~f3"
set "PRESET=%~4"
if not defined PRESET set "PRESET=Balanced"
if not "%PRESET%"=="Balanced" if not "%PRESET%"=="PSP-QoL" if not "%PRESET%"=="Balanced-Plus" goto release_usage
if exist "%OUT%" (
    echo Choose a new output directory.
    exit /b 1
)
call "%~f0" "%SOURCE%"
if errorlevel 1 exit /b 1
mkdir "%OUT%"
if errorlevel 1 exit /b 1
call "%~f0" image create "%SOURCE%" "%OUT%\TOD2-%PRESET%.iso" %PRESET%
if errorlevel 1 exit /b 1
"%XDELTA3%" -e -D -A -s "%SOURCE%" "%OUT%\TOD2-%PRESET%.iso" "%OUT%\candidate.tmp"
if errorlevel 1 exit /b 1
"%XDELTA3%" -d -D -s "%SOURCE%" "%OUT%\candidate.tmp" "%OUT%\TOD2-rebuilt.iso"
if errorlevel 1 exit /b 1
tools\image.exe compare "%OUT%\TOD2-%PRESET%.iso" "%OUT%\TOD2-rebuilt.iso"
if errorlevel 1 exit /b 1
ren "%OUT%\candidate.tmp" TOD2-SLPS-25172-%PRESET%.xdelta
exit /b %errorlevel%

:release_usage
echo Usage: build.cmd release ^<original.iso^> ^<new-directory^> [Balanced^|PSP-QoL^|Balanced-Plus]
exit /b 1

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
if not "%~2"=="" goto catalog
if not exist PS2\*.iso goto editor_compile
:catalog
"%FTLC%" %FLAGS% -o tools/catalog.exe tools/catalog.c %COMMON%
if errorlevel 1 exit /b 1
tools\catalog.exe %2 > tools\retail.inc.tmp
if errorlevel 1 exit /b 1
move /y tools\retail.inc.tmp tools\retail.inc >nul
if errorlevel 1 exit /b 1
set "FLAGS=-std=c23 -march=x86-64 -Wall -Wextra -DTOD_CATALOG"
:editor_compile
"%FTLC%" %FLAGS% -o tod2-save.exe tools/save_main.c %EDITOR_SRC% tools/save_gui.c
exit /b %errorlevel%

:save_test
"%FTLC%" %FLAGS% -o tools/save_test.exe tools/save_test.c %EDITOR_SRC% %COMMON%
if errorlevel 1 exit /b 1
tools\save_test.exe %2 %3
exit /b %errorlevel%
