@echo off
rem Builds and runs the Kalman filter tests on the laptop
setlocal
cd /d "%~dp0"

call "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat" >nul 2>nul

if not exist build mkdir build
cl /nologo /std:c++17 /EHsc /W4 /I"..\..\lib\estimation\src" /I"..\..\lib\core\src" /I"..\..\config" /Fo"build\\" /Fe"build\test.exe" test_main.cpp "..\..\lib\estimation\src\vertical_filters\four_state_filter.cpp"
if errorlevel 1 exit /b 1

build\test.exe
