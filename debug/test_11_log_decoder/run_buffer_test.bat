@echo off
rem Builds and runs the memory buffer and logger test on the laptop.
rem   run_buffer_test.bat            uses the real log_record.cpp
rem   run_buffer_test.bat standins   works before log_record.cpp is written
setlocal
cd /d "%~dp0"

set RECORD="..\..\lib\logging\src\log_record.cpp"
if /i "%~1"=="standins" set RECORD=/DUSE_STAND_INS

call "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat" >nul 2>nul

if not exist build mkdir build
cl /nologo /std:c++17 /EHsc /W4 /DBREADBOARD /I"..\..\lib\logging\src" /I"..\..\lib\core\src" /I"..\..\lib\hal\src" /I"..\..\config" /I"..\..\config\calibration\2027\breadboard" /Fo"build\\" /Fe"build\buffer_test.exe" test_buffer.cpp "..\..\lib\logging\src\log_buffer.cpp" "..\..\lib\logging\src\logging.cpp" "..\..\lib\hal\src\board_clock_fake.cpp" %RECORD%
if errorlevel 1 exit /b 1

build\buffer_test.exe
