@echo off
rem Compile Ampire (VST3) en local, sans Internet. Prerequis : Visual Studio 2022 (charge "Developpement desktop C++") et CMake.
cd /d "%~dp0"
cmake -B build -G "Visual Studio 17 2022" -A x64 || goto :err
cmake --build build --config Release --target Ampire_VST3 --parallel || goto :err
if not exist out mkdir out
xcopy /E /I /Y "build\Ampire_artefacts\Release\VST3\Ampire.vst3" "out\Ampire.vst3" >nul
echo.
echo Termine : out\Ampire.vst3  (a copier dans C:\Program Files\Common Files\VST3)
pause
exit /b 0
:err
echo.
echo ECHEC de la compilation (voir les messages ci-dessus).
pause
exit /b 1
