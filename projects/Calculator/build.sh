#!/bin/sh
set -eu
cd "$(dirname "$0")"
mkdir -p build/app build/tests dist
javac --release 17 -encoding UTF-8 -d build/app src/Calculator.java
javac --release 17 -encoding UTF-8 -cp build/app -d build/tests tests/CalculatorTest.java
java -cp build/app:build/tests CalculatorTest
jar --create --file dist/Calculator.jar --main-class Calculator -C build/app .
