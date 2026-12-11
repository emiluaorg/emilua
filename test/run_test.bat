:: DO NOT CALL THIS SCRIPT DIRECTLY.
:: Run `meson test` on the build dir.
@ECHO OFF

SET "HEADER="
SET /P HEADER=<"%3.out"
IF NOT DEFINED HEADER (
    ECHO Missing test header in %3.out 1>&2
    EXIT /B 2
)
IF NOT "%HEADER:~0,13%"=="# exit-code: " (
    ECHO Invalid test header in %3.out 1>&2
    EXIT /B 2
)
SET "EXPECTED_EXIT_CODE=%HEADER:~13%"
ECHO(%EXPECTED_EXIT_CODE%|FINDSTR /R /X "[0-9][0-9]*" >NUL
IF ERRORLEVEL 1 (
    ECHO Invalid exit code in %3.out 1>&2
    EXIT /B 2
)

MKDIR "%TEMP%\emilua-test" 2> NUL
DEL "%TEMP%\emilua-test\%~n3" 2> NUL

( "%EMILUA_BIN%" "%3.lua" 2>&1 & ^> "%TEMP%\emilua-test\%~n3" CALL ECHO %%^^ERRORLEVEL%% ) | "%AWK_BIN%" -v "TEST=%3" -f "%APPVEYOR_FIXUP%" -f "%ERRNO_SED%" -f "%2"

IF ERRORLEVEL 1 EXIT /B %ERRORLEVEL%

FOR /F "usebackq" %%A IN ("%TEMP%\emilua-test\%~n3") DO SET "ACTUAL_EXIT_CODE=%%A"
DEL "%TEMP%\emilua-test\%~n3"
IF NOT "%ACTUAL_EXIT_CODE%"=="%EXPECTED_EXIT_CODE%" (
    ECHO Expected exit status %EXPECTED_EXIT_CODE%, got %ACTUAL_EXIT_CODE% 1>&2
    EXIT /B 2
)
EXIT /B 0
