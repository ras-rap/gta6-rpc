@echo off
rem Builds the stand-in ViceHook.dll, the host, and copies the plugin beside them. Run build.bat at the root first.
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
    echo Visual Studio 2022 with the C++ workload was not found.
    exit /b 1
  )
  call "!VCVARS!" >nul
)
pushd "%~dp0"
cl /nologo /LD /O2 /EHsc /MT /utf-8 /std:c++17 /DNDEBUG /DNOMINMAX /DWIN32_LEAN_AND_MEAN /I "..\..\SDK\inc" ^
  fakehook.cpp /Fo:fakehook.obj /Fe:ViceHook.dll || (popd & exit /b 1)
rc /nologo /fo larpver.res larpver.rc || (popd & exit /b 1)
cl /nologo /LD /O2 /EHsc /MT /DNDEBUG larpstub.cpp larpver.res /Fo:larpstub.obj /Fe:larp.exe || (popd & exit /b 1)
rc /nologo /fo vodkalauncher.res vodkalauncher.rc || (popd & exit /b 1)
cl /nologo /LD /O2 /EHsc /MT /DNDEBUG larpstub.cpp /Fo:vodkastub.obj /Fe:vodka.exe || (popd & exit /b 1)
cl /nologo /LD /O2 /EHsc /MT /DNDEBUG larpstub.cpp vodkalauncher.res /Fo:vodkalauncher.obj /Fe:vodka-launcher.exe || (popd & exit /b 1)
rc /nologo /fo minixs.res minixs.rc || (popd & exit /b 1)
cl /nologo /LD /O2 /EHsc /MT /DNDEBUG larpstub.cpp minixs.res /Fo:minixsstub.obj /Fe:minixs.exe || (popd & exit /b 1)
cl /nologo /O2 /EHsc /MT /utf-8 /std:c++17 /W4 /WX /DNDEBUG /DNOMINMAX ^
  host.cpp /Fo:host.obj /Fe:smoketest.exe || (popd & exit /b 1)
rem The plugin under test, built from src\ with its own pipe name so a real Discord client is not in the way.
if not exist asi mkdir asi
cl /nologo /LD /O2 /EHsc /MT /W4 /WX /utf-8 /std:c++17 /DNDEBUG /DNOMINMAX /DWIN32_LEAN_AND_MEAN ^
  /DGTA6RPC_TEST_PIPES /I "..\..\SDK\inc" ^
  "..\..\src\config.cpp" "..\..\src\discord.cpp" "..\..\src\gamestate.cpp" "..\..\src\layer.cpp" "..\..\src\places.cpp" "..\..\src\playtime.cpp" ^
  "..\..\src\plugin.cpp" "..\..\src\progress.cpp" "..\..\src\vhapi.cpp" ^
  /Fo:asi\ /Fe:GTA6RPC.asi /link /LIBPATH:"..\..\SDK\lib" ViceHook.lib version.lib || (popd & exit /b 1)
rem The same plugin with a Discord application id baked in, for the players need no app of their own test.
cl /nologo /LD /O2 /EHsc /MT /W4 /WX /utf-8 /std:c++17 /DNDEBUG /DNOMINMAX /DWIN32_LEAN_AND_MEAN ^
  /DGTA6RPC_TEST_PIPES "-DGTA6RPC_APP_ID=\"987654321098765432\"" /I "..\..\SDK\inc" ^
  "..\..\src\config.cpp" "..\..\src\discord.cpp" "..\..\src\gamestate.cpp" "..\..\src\layer.cpp" "..\..\src\places.cpp" "..\..\src\playtime.cpp" ^
  "..\..\src\plugin.cpp" "..\..\src\progress.cpp" "..\..\src\vhapi.cpp" ^
  /Fo:asi\ /Fe:GTA6RPC-shipped.asi /link /LIBPATH:"..\..\SDK\lib" ViceHook.lib version.lib || (popd & exit /b 1)
popd
echo built tests\smoke\ViceHook.dll, smoketest.exe and GTA6RPC.asi
