@echo off
setlocal
cd /d "%~dp0"
if not exist build\app mkdir build\app
if not exist build\tests mkdir build\tests
if not exist dist mkdir dist
javac --release 17 -encoding UTF-8 -d build\app src\Calculator.java || exit /b 1
javac --release 17 -encoding UTF-8 -cp build\app -d build\tests tests\CalculatorTest.java || exit /b 1
java -cp "build\app;build\tests" CalculatorTest || exit /b 1
jar --create --file dist\Calculator.jar --main-class Calculator -C build\app . || exit /b 1
