@echo off
setlocal
cd /d "%~dp0"
if not exist bin mkdir bin
where cl >nul 2>nul
if not errorlevel 1 goto :msvc
where g++ >nul 2>nul
if not errorlevel 1 goto :gnu
echo MiniDB source build requires a C++17 compiler.
echo For the no-install showcase, open index.html instead.
echo With Visual Studio Build Tools, run this script from the x64 Native Tools prompt.
pause
exit /b 1
:msvc
cl /nologo /std:c++17 /EHsc /W4 /O2 /utf-8 src\minidb.cpp src\sql.cpp src\main.cpp /Febin\minidb.exe /Fobin\
goto :done
:gnu
g++ -std=c++17 -O2 -Wall -Wextra -Wpedantic src\minidb.cpp src\sql.cpp src\main.cpp -o bin\minidb.exe
:done
if errorlevel 1 exit /b 1
bin\minidb.exe --help
echo Try: bin\minidb.exe demo
pause
