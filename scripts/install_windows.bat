@echo off
rem Copies the built plugin to the system VST3 folder. Run as administrator.
setlocal
cd /d "%~dp0\.."

set "SRC=build\BAU_TapeLibrary_artefacts\Release\VST3\BAU TAPE LIBRARY.vst3"
set "DST=%CommonProgramFiles%\VST3\BAU TAPE LIBRARY.vst3"

if not exist "%SRC%" (
    echo Plugin not found. Run scripts\build_windows.bat first.
    exit /b 1
)

xcopy /E /I /Y "%SRC%" "%DST%\" || (
    echo Copy failed. Right-click this script and choose "Run as administrator".
    exit /b 1
)
echo Installed to %DST%
echo Now rescan plugins in your host.
