@echo off
rem Steady Loader: builds steady_loader.dll with Visual Studio (the "x64 Native Tools" compiler) and installs it.
rem   build.bat                      builds, then installs into the game's mods folder (Steam's default place)
rem   build.bat "D:\Games\Dirt Town\mods"   ... or into that mods folder
rem   build.bat none                 builds only
rem Close the game first: Windows will not replace a DLL the game has loaded.
setlocal
cd /d "%~dp0"
where cl >nul 2>nul
if errorlevel 1 (
  for %%E in (Community Professional Enterprise BuildTools) do (
    if exist "C:\Program Files\Microsoft Visual Studio\2022\%%E\VC\Auxiliary\Build\vcvars64.bat" (
      call "C:\Program Files\Microsoft Visual Studio\2022\%%E\VC\Auxiliary\Build\vcvars64.bat" >nul
      goto :havecl
    )
  )
  echo Could not find Visual Studio's C++ compiler. Run this from "x64 Native Tools Command Prompt for VS 2022".
  exit /b 1
)
:havecl
if not exist build mkdir build
cl /nologo /O2 /MT /EHa /std:c++20 /utf-8 /DNDEBUG /W3 /D_CRT_SECURE_NO_WARNINGS /DNOMINMAX /Isdk /Isrc ^
   src\game.cpp /Fobuild\ /Fe:build\steady_loader.dll /LD /link user32.lib
if errorlevel 1 (echo Build failed. & exit /b 1)
if /i "%~1"=="none" (echo Built build\steady_loader.dll. Nothing installed. & exit /b 0)

set "MODS=%~1"
if "%MODS%"=="" set "MODS=C:\Program Files (x86)\Steam\steamapps\common\Dirt Town\mods"
if not exist "%MODS%\" (
  echo Built build\steady_loader.dll. "%MODS%" was not found: copy build\steady_loader.dll and mod\mod.toml
  echo into ^<your Dirt Town folder^>\mods\steady_loader\.
  exit /b 0
)
if not exist "%MODS%\steady_loader" mkdir "%MODS%\steady_loader"
copy /y build\steady_loader.dll "%MODS%\steady_loader\" >nul || (echo Could not copy the DLL: is the game still running? & exit /b 1)
copy /y mod\mod.toml "%MODS%\steady_loader\" >nul
echo Installed into "%MODS%\steady_loader". Start the game and load a site; README.md has the keys.
