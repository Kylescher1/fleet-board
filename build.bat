@echo off
rem Fleet Board: builds fleet_board.dll with Visual Studio (the "x64 Native Tools" compiler) and installs it.
rem   build.bat                      builds, then installs into the game's mods folder (Steam's default place)
rem   build.bat "D:\Games\Dirt Town\mods"   ... or into that mods folder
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
where python >nul 2>nul && python tools\embed.py web\index.html src\web_page.cpp
if errorlevel 1 (where py >nul 2>nul && py -3 tools\embed.py web\index.html src\web_page.cpp)
cl /nologo /O2 /MT /EHa /std:c++20 /utf-8 /DNDEBUG /W3 /D_CRT_SECURE_NO_WARNINGS /DNOMINMAX /Isdk /Isrc ^
   src\game.cpp src\board.cpp src\board_digger.cpp src\board_route.cpp src\board_works.cpp src\nav.cpp src\regrade.cpp src\board_roll.cpp src\roadcond.cpp src\board_fill.cpp src\board_keepout.cpp src\board_wait.cpp src\board_site.cpp src\board_level.cpp src\manual.cpp src\team.cpp src\json.cpp src\web.cpp src\web_page.cpp src\survey.cpp ^
   /Fobuild\ /Fe:build\fleet_board.dll /LD /link user32.lib ws2_32.lib shell32.lib
if errorlevel 1 (echo Build failed. & exit /b 1)

set "MODS=%~1"
if "%MODS%"=="" set "MODS=C:\Program Files (x86)\Steam\steamapps\common\Dirt Town\mods"
if not exist "%MODS%\" (
  echo Built build\fleet_board.dll. "%MODS%" was not found: copy build\fleet_board.dll, mod\mod.toml and web\index.html
  echo into ^<your Dirt Town folder^>\mods\fleet_board\ ^(index.html into a web\ folder there^).
  exit /b 0
)
if not exist "%MODS%\fleet_board\web" mkdir "%MODS%\fleet_board\web"
copy /y build\fleet_board.dll "%MODS%\fleet_board\" >nul || (echo Could not copy the DLL: is the game still running? & exit /b 1)
copy /y mod\mod.toml "%MODS%\fleet_board\" >nul
copy /y web\index.html "%MODS%\fleet_board\web\" >nul
echo Installed into "%MODS%\fleet_board". Start the game, load a site, press F5 (or open http://127.0.0.1:8787/).
