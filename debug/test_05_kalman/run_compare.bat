@echo off
rem Compares our Kalman filter with last year's on the laptop
setlocal
cd /d "%~dp0"

call "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat" >nul 2>nul

if not exist build mkdir build
cl /nologo /std:c++17 /EHsc /W4 /I"..\..\lib\estimation\src" /I"..\..\config" /Fo"build\\" /Fe"build\compare.exe" compare_last_year.cpp "..\..\lib\estimation\src\vertical_filters\four_state_filter.cpp"
if errorlevel 1 exit /b 1

build\compare.exe
