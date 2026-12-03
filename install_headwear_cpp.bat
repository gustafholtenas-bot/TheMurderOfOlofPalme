@echo off
cd /d "%~dp0"
py -3 install_headwear_cpp.py
if errorlevel 1 (
  echo.
  echo The installer failed. No C++ file was replaced.
  pause
  exit /b 1
)
echo.
echo Fardigt! Kompilera TMOPEngine.
pause
