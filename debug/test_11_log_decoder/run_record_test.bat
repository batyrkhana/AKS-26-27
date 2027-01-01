@echo off
setlocal
cd /d "%~dp0"

call "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat" >nul 2>nul

if not exist build mkdir build

echo ----- breadboard -----
call :buildAndRun breadboard /DBREADBOARD
if not %errorlevel%==0 exit /b 1

echo ----- fullscale -----
call :buildAndRun fullscale
exit /b %errorlevel%

:buildAndRun
cl /nologo /std:c++17 /EHsc /W4 %2 /DCODE_VERSION=\"laptop-test\" /I"..\..\lib\logging\src" /I"..\..\lib\core\src" /I"..\..\config" /I"..\..\config\calibration\2027\%1" /Fo"build\\" /Fe"build\test_record.exe" test_record.cpp "..\..\lib\logging\src\log_record.cpp"
if errorlevel 1 exit /b 1
build\test_record.exe
exit /b %errorlevel%
