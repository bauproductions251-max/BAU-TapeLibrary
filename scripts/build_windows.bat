@echo off
rem Builds the VST3 with Visual Studio 2022 (Desktop development with C++) and CMake.
rem Run from the project folder:  scripts\build_windows.bat
setlocal
cd /d "%~dp0\.."

where cmake >nul 2>nul
if errorlevel 1 (
    echo CMake was not found. Install CMake and Visual Studio 2022 with "Desktop development with C++".
    exit /b 1
)

cmake -S . -B build -G "Visual Studio 17 2022" -A x64 -DBAU_BUILD_PLUGIN=ON || exit /b 1
cmake --build build --config Release --target BAU_TapeLibrary_VST3 --parallel || exit /b 1

echo.
echo Built: build\BAU_TapeLibrary_artefacts\Release\VST3\BAU TAPE LIBRARY.vst3
echo The Visual Studio solution is build\BAU_TapeLibrary.sln
