@echo off
rem simtest.bat <source copy>: builds and runs the simulator tests with Visual Studio
cd /d "%~1"
call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" >nul
if not exist build\t mkdir build\t
cl /nologo /O2 /MT /EHsc /std:c++20 /utf-8 /Zc:preprocessor /W3 /D_CRT_SECURE_NO_WARNINGS /DNOMINMAX /Isrc /Isim src\board.cpp src\board_digger.cpp src\board_route.cpp src\board_works.cpp src\json.cpp src\nav.cpp src\regrade.cpp src\board_roll.cpp src\roadcond.cpp src\board_fill.cpp src\board_keepout.cpp src\board_wait.cpp src\board_site.cpp src\board_level.cpp src\manual.cpp src\team.cpp sim\sim.cpp sim\tests.cpp %~3 /Fobuild\t\ /Fe:build\t\tests.exe ws2_32.lib || exit /b 1
build\t\tests.exe %~2
