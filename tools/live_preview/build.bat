@echo off
cd /d "%~dp0\..\.."
call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" >nul 2>nul
if not exist build\preview mkdir build\preview
cl /nologo /O2 /MT /EHsc /std:c++20 /utf-8 /W3 /D_CRT_SECURE_NO_WARNINGS /DNOMINMAX /Isrc tools\live_preview\preview.cpp src\survey.cpp src\web.cpp src\web_page.cpp src\board.cpp src\board_digger.cpp src\board_route.cpp src\board_site.cpp src\board_level.cpp src\manual.cpp src\board_fill.cpp src\board_keepout.cpp src\board_wait.cpp src\board_works.cpp src\board_roll.cpp src\nav.cpp src\regrade.cpp src\team.cpp src\roadcond.cpp src\json.cpp /Fobuild\preview\ /Fe:build\preview\preview.exe /link ws2_32.lib
