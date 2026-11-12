@echo off
rem Builds everything with g++ (use this if you do not have "make").
if not exist build mkdir build
set FLAGS=-std=c++17 -O2 -Wall -Wextra -pthread -Iinclude

echo Building pandemic.exe ...
g++ %FLAGS% src\main.cpp -o build\pandemic.exe
if errorlevel 1 goto fail
echo Building sweep.exe ...
g++ %FLAGS% src\sweep.cpp -o build\sweep.exe
if errorlevel 1 goto fail
echo Building test_units.exe ...
g++ %FLAGS% tests\test_units.cpp -o build\test_units.exe
if errorlevel 1 goto fail

echo BUILD OK
exit /b 0

:fail
echo BUILD FAILED
exit /b 1
