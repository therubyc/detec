@echo off
rem Detec: builds Detec Drive and Detec Rack with the Visual Studio Build Tools (MSVC + bundled CMake/Ninja).
setlocal
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
for /f "usebackq delims=" %%i in (`"%VSWHERE%" -latest -products * -property installationPath`) do set "VSDIR=%%i"
if not defined VSDIR (echo Visual Studio Build Tools not found. & pause & exit /b 1)
call "%VSDIR%\Common7\Tools\VsDevCmd.bat" -arch=x64 -host_arch=x64 >nul
cd /d "%~dp0"
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release || (pause & exit /b 1)
cmake --build build --target DetecDrive_VST3 DetecDrive_Standalone DetecRack_VST3 DetecRack_Standalone DetecPatch_VST3 DetecPatch_Standalone || (pause & exit /b 1)
echo.
echo Fertig. VST3-Ordner zum Einbinden in Ableton:
echo   %~dp0build\DetecDrive_artefacts\Release\VST3
echo   %~dp0build\DetecRack_artefacts\Release\VST3
echo   %~dp0build\DetecPatch_artefacts\Release\VST3
pause
