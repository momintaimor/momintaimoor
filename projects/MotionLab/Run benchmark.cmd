@echo off
setlocal
cd /d "%~dp0"
if not exist ".venv\Scripts\python.exe" (
  where py >nul 2>&1
  if errorlevel 1 (
    python -m venv .venv
  ) else (
    py -3 -m venv .venv
  )
  if errorlevel 1 goto failed
)
if not exist ".venv\motionlab-ready" (
  ".venv\Scripts\python.exe" -m pip install -r requirements.txt
  if errorlevel 1 goto failed
  echo ready > ".venv\motionlab-ready"
)
".venv\Scripts\python.exe" -m motionlab demo --out runs/demo
if errorlevel 1 goto failed
explorer "runs\demo"
echo Open MotionLab.html is the no-install demo. Newly analyzed files are in runs\demo.
pause
exit /b 0
:failed
echo Benchmark did not start. Check that Python 3.10+ is installed and internet is available for the first dependency install.
pause
exit /b 1
