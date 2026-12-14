@echo off
cd /d "%~dp0"
call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" >nul 2>nul
cl /nologo /O2 /MT /EHsc /std:c++20 /D_CRT_SECURE_NO_WARNINGS /DNOMINMAX /I"..\sdk" fakeloader.cpp /LD /Fe:version.dll || exit /b 1
cl /nologo /O2 /MT /EHsc /std:c++20 /D_CRT_SECURE_NO_WARNINGS /DNOMINMAX host.cpp /Fe:host.exe || exit /b 1
