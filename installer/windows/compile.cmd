@echo off
rem Compiles the installer in this folder with Inno Setup 7, which must be installed.
setlocal
set "ISCC=%LOCALAPPDATA%\Programs\Inno Setup 7\ISCC.exe"
if not exist "%ISCC%" set "ISCC=%ProgramFiles%\Inno Setup 7\ISCC.exe"
if not exist "%ISCC%" set "ISCC=%ProgramFiles(x86)%\Inno Setup 7\ISCC.exe"
if not exist "%ISCC%" (
  echo [INST-TOOL] Inno Setup 7 not found: get it from https://jrsoftware.org/isdl.php
  exit /b 1
)
"%ISCC%" /Qp "%~dp0spyglass.iss"
