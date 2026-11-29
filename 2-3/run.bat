@echo off
chcp 65001 >nul
cd /d "%~dp0"
set OCV=D:\opencv\build
set "PATH=%OCV%\x64\vc15\bin;%PATH%"
if not exist build\main.exe call :build || (pause & exit /b 1)
build\main.exe %*
pause
exit /b 0

:build
call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" >nul
if not exist build mkdir build
cl /nologo /EHsc /O2 /std:c++17 /utf-8 /MD /I"%OCV%\include" src\main.cpp /Fobuild\ /Febuild\main.exe /link /LIBPATH:"%OCV%\x64\vc15\lib" opencv_world460.lib
exit /b %errorlevel%