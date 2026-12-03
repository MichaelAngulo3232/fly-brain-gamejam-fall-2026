@echo off
setlocal
cd /d "%~dp0"

set "UE=C:\Program Files\Epic Games\UE_5.8"
if not exist "%UE%\Engine\Build\BatchFiles\Build.bat" goto noengine

echo Building the C++ code. First time takes a few minutes, after that it's quick.
call "%UE%\Engine\Build\BatchFiles\Build.bat" fruit_fly_gameEditor Win64 Development -Project="%~dp0fruit_fly_game.uproject" -WaitMutex
if errorlevel 1 goto buildfailed

start "" "%UE%\Engine\Binaries\Win64\UnrealEditor.exe" "%~dp0fruit_fly_game.uproject"
exit /b 0

:noengine
echo Could not find Unreal 5.8 at:
echo %UE%
echo Right-click this file, Edit, and change the "set UE=" line to your Unreal folder.
pause
exit /b 1

:buildfailed
echo.
echo Build failed. Make sure Unreal is closed, then screenshot the first error above and send it to Michael.
pause
exit /b 1
