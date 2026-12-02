@echo off
cd /d "%~dp0"
py -3 gui\batch_gui.py
if errorlevel 1 pause
