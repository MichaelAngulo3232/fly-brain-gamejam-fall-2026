@echo off
setlocal
cd /d "%~dp0"

rem Finds Unreal 5.8 by itself, on any drive. Nobody needs to edit this file.
set "UE="
set "SAVED_PATH=%~dp0Saved\UnrealPath.txt"

rem 1. A folder typed in here before (kept only on this computer, not in git)
if exist "%SAVED_PATH%" (
    for /f "usebackq delims=" %%P in ("%SAVED_PATH%") do call :try "%%P"
)
if defined UE goto found

rem 2. Where the Epic Games Launcher installed 5.8
for %%R in (64 32) do (
    for /f "tokens=2,*" %%A in ('reg query "HKLM\SOFTWARE\EpicGames\Unreal Engine\5.8" /v InstalledDirectory /reg:%%R 2^>nul ^| find "InstalledDirectory"') do call :try "%%B"
)
if defined UE goto found

rem 3. The usual install folders, on every drive
for %%D in (C D E F G H I J K L M N O P Q R S T U V W X Y Z) do (
    call :try "%%D:\Program Files\Epic Games\UE_5.8"
    call :try "%%D:\Epic Games\UE_5.8"
    call :try "%%D:\UE_5.8"
)
if defined UE goto found

rem 4. Still not found: ask once and remember it
echo Could not find Unreal 5.8 on this computer.
echo Paste your Unreal folder (the one that has the Engine folder in it), then press Enter.
echo Example: D:\Program Files\Epic Games\UE_5.8
set "TYPED="
set /p "TYPED=> "
if not defined TYPED goto noengine
set "TYPED=%TYPED:"=%"
call :try "%TYPED%"
if not defined UE goto noengine
if not exist "%~dp0Saved" mkdir "%~dp0Saved"
> "%SAVED_PATH%" echo %UE%

:found
echo Using Unreal at: %UE%
echo Building the C++ code. First time takes a few minutes, after that it's quick.
call "%UE%\Engine\Build\BatchFiles\Build.bat" fruit_fly_gameEditor Win64 Development -Project="%~dp0fruit_fly_game.uproject" -WaitMutex
if errorlevel 1 goto buildfailed

start "" "%UE%\Engine\Binaries\Win64\UnrealEditor.exe" "%~dp0fruit_fly_game.uproject"
exit /b 0

rem Uses the folder only if it really has Unreal in it
:try
if defined UE exit /b 0
set "CANDIDATE=%~1"
if not defined CANDIDATE exit /b 0
if "%CANDIDATE:~-1%"=="\" set "CANDIDATE=%CANDIDATE:~0,-1%"
if exist "%CANDIDATE%\Engine\Build\BatchFiles\Build.bat" set "UE=%CANDIDATE%"
exit /b 0

:noengine
echo That isn't an Unreal 5.8 folder (it needs the Engine folder inside it). Double-click this file to try again.
pause
exit /b 1

:buildfailed
echo.
echo Build failed. Make sure Unreal is closed, then screenshot the first error above and send it to Michael.
pause
exit /b 1
