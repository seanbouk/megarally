@echo off
rem Open the car tool: make cars from photos. See docs\art.md.
cd /d "%~dp0"
python tools\car_tool.py
if errorlevel 1 pause
