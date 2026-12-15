@echo off
setlocal
set "UE=D:\ue\UE_5.9\Engine\Binaries\Win64\UnrealEditor.exe"
set "PROJECT=%~dp0Frontier.uproject"
set "MAP=%~dp0Content\SaintCity\Maps\L_CopperSun.umap"
if not exist "%UE%" goto missing
if not exist "%PROJECT%" goto missing
if not exist "%MAP%" goto missing
if not exist "%~dp0.agents\mcp_config.json" goto missing
powershell.exe -NoLogo -NoProfile -Command "$ErrorActionPreference='Stop';$match=Get-CimInstance Win32_Process -Filter 'Name=''UnrealEditor.exe'' OR Name=''UnrealEditor-Cmd.exe''' | Where-Object { $_.CommandLine -and $_.CommandLine.Replace('/','\').IndexOf($env:PROJECT,[StringComparison]::OrdinalIgnoreCase) -ge 0 }; if ($match) { exit 2 }; if (Get-NetTCPConnection -State Listen -LocalPort 8000 -ErrorAction SilentlyContinue) { exit 3 }; exit 0"
if errorlevel 3 goto busy
if errorlevel 2 goto running
if errorlevel 1 goto failed
if /i "%~1"=="--check" (
  echo Ready to start Golden Frontier. No editor launched.
  exit /b 0
)
start "Golden Frontier" /D "%~dp0." "%UE%" "%PROJECT%" /Game/SaintCity/Maps/L_CopperSun -ModelContextProtocolStartServer -ModelContextProtocolPort=8000 -NoSplash -NoLiveCoding
exit /b %ERRORLEVEL%
:missing
echo Check UE 5.9, Frontier.uproject, the level and .agents in this project folder.
goto failed
:busy
echo Port 8000 is already in use. Check the editor instance before connecting.
goto failed
:running
echo Golden Frontier is already running. Reuse the existing editor and check Unreal MCP.
goto failed
:failed
if /i not "%~1"=="--check" pause
exit /b 1
