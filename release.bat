@echo off
rem Builds the zipped release players need no setup for: the plugin with a Discord application id compiled in.
rem
rem   release.bat 123456789012345678
rem
rem Before running it, make that application once at https://discord.com/developers/applications and upload an image
rem with the key "gta6" under Rich Presence -> Art Assets. An id is public: it only decides which app's name and art
rem the card wears.
setlocal enabledelayedexpansion
if "%~1"=="" (
  echo usage: release.bat ^<discord application id^>
  echo.
  echo Without an id the build works, but every player has to make their own Discord application
  echo and put its id in GTA6RPC.ini. See README.md, "Discord application".
  exit /b 2
)
set "APPID=%~1"
echo %APPID%| findstr /r "^[0-9][0-9]*$" >nul || (
  echo "%APPID%" is not a Discord application id: 17 to 20 digits.
  exit /b 2
)
if "%APPID:~16%"=="" (
  echo "%APPID%" is too short for a Discord application id: 17 to 20 digits.
  exit /b 2
)

call "%~dp0build.bat" %APPID% || exit /b 1
if not exist "%~dp0build\GTA6RPC.asi" (
  echo build\GTA6RPC.asi is missing.
  exit /b 1
)
rem The id has to be in the file: a build that silently shipped without it would make every player set one up.
findstr /m /c:"%APPID%" "%~dp0build\GTA6RPC.asi" >nul || (
  echo the application id is not in build\GTA6RPC.asi: check build.bat's /DGTA6RPC_APP_ID
  exit /b 1
)

rem The version is in the plugin; the zip is named after it.
for /f "usebackq tokens=3 delims= " %%v in (`findstr /c:"define GTA6RPC_VERSION" "%~dp0src\version.h"`) do set "VERSION=%%~v"
set "VERSION=%VERSION:"=%"
set "OUT=%~dp0dist\GTA6RPC-%VERSION%"
if exist "%OUT%" rmdir /s /q "%OUT%"
mkdir "%OUT%" 2>nul
copy /y "%~dp0build\GTA6RPC.asi" "%OUT%\GTA6RPC.asi" >nul || (echo cannot copy the plugin & exit /b 1)
for %%f in (README.md NOTICE.md LICENSE) do (
  copy /y "%~dp0%%f" "%OUT%\%%f" >nul || (echo cannot copy %%f & exit /b 1)
)
powershell -NoProfile -Command "Compress-Archive -Path '%OUT%\*' -DestinationPath '%OUT%.zip' -Force" || (echo cannot write the zip & exit /b 1)

echo.
echo shipped: %OUT%.zip
echo   GTA6RPC.asi   with Discord application %APPID% compiled in
echo   README.md, NOTICE.md, LICENSE
echo.
echo players: unzip, copy GTA6RPC.asi into the mods folder holding ViceHook.dll, start the game.
echo nothing else: no Discord app, no GTA6RPC.ini, no key press.
