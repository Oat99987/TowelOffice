@echo off
setlocal
REM TowelOffice Windows build wrapper.
REM Runs the PowerShell build script with ExecutionPolicy Bypass so it works without changing system policy.

set SCRIPT_DIR=%~dp0
where pwsh >nul 2>nul
if %ERRORLEVEL%==0 (
  pwsh -NoProfile -ExecutionPolicy Bypass -File "%SCRIPT_DIR%build.ps1" %*
  exit /b %ERRORLEVEL%
)

where powershell >nul 2>nul
if %ERRORLEVEL%==0 (
  powershell -NoProfile -ExecutionPolicy Bypass -File "%SCRIPT_DIR%build.ps1" %*
  exit /b %ERRORLEVEL%
)

echo ERROR: PowerShell was not found. Install PowerShell 7 (pwsh) or ensure Windows PowerShell is available.
exit /b 1
