@echo off
rem INSANITY — double-click to play (interactive console REPL).
rem Arguments pass through:  play.bat demo   play.bat test   play.bat selftest
cd /d "%~dp0"
build\insanity.exe %*
if errorlevel 1 (
  echo.
  echo(insanity exited with an error — see messages above.
  pause
)
