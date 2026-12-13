@echo off
rem Builds build\GTA6RPC.asi with the Visual Studio 2022 C++ tools (x64). Static runtime, like ViceHook.
setlocal enabledelayedexpansion
if not defined VCINSTALLDIR (
  set "VCVARS="
  for %%d in (
    "%ProgramFiles%\Microsoft Visual Studio\2022\Community"
    "%ProgramFiles%\Microsoft Visual Studio\2022\Professional"
    "%ProgramFiles%\Microsoft Visual Studio\2022\Enterprise"
    "%ProgramFiles%\Microsoft Visual Studio\2022\BuildTools"
  ) do if exist "%%~d\VC\Auxiliary\Build\vcvars64.bat" set "VCVARS=%%~d\VC\Auxiliary\Build\vcvars64.bat"
  if not defined VCVARS (
    echo Visual Studio 2022 with the C++ workload was not found. Run this from a Developer Command Prompt instead.
    exit /b 1
  )
  call "!VCVARS!" >nul
)
if not exist "%~dp0build" mkdir "%~dp0build"
pushd "%~dp0"
cl /nologo /LD /O2 /EHsc /W4 /WX /utf-8 /std:c++17 /MT /DNDEBUG /DNOMINMAX /DWIN32_LEAN_AND_MEAN ^
  /Fo:build\ /Fe:build\GTA6RPC.asi /I SDK\inc src\config.cpp src\discord.cpp src\gamestate.cpp ^
  src\layer.cpp src\plugin.cpp src\progress.cpp src\vhapi.cpp ^
  /link /LIBPATH:SDK\lib ViceHook.lib version.lib
set "RC=%ERRORLEVEL%"
popd
if not "%RC%"=="0" exit /b %RC%
echo built build\GTA6RPC.asi
