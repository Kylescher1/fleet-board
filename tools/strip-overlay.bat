@echo off
rem Fleet Board: the haul line strip in a small always-on-top window over the top of the Dirt Town window.
rem Start the game and load a site first. Options go after the name, for example:
rem   strip-overlay.bat -ClickThrough -Opacity 0.7 -Width 900
rem Keys while it runs: Ctrl+Alt+T click-through on/off, Ctrl+Alt+H hide/show, Ctrl+Alt+Q close.
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0strip-overlay.ps1" %*
if errorlevel 1 pause
