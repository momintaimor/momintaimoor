@echo off
setlocal
cd /d "%~dp0"
where java.exe >nul 2>nul
if errorlevel 1 (
  echo Java 17 or newer is required. Install Java and try again.
  pause
  exit /b 1
)
if not exist "dist\Calculator.jar" (
  echo Calculator.jar is missing. Keep the extracted folders together.
  pause
  exit /b 1
)
java.exe -jar "dist\Calculator.jar" %*
if errorlevel 1 (
  pause
  exit /b 1
)
