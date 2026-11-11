@echo off
rem Builds, then runs all tests.
call build.bat
if errorlevel 1 exit /b 1
build\test_units.exe
if errorlevel 1 exit /b 1
python tests\run_tests.py
