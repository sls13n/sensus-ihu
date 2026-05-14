@echo off
setlocal

call "C:\Program Files (x86)\Microsoft Visual Studio 9.0\VC\vcvarsall.bat" x86
if errorlevel 1 exit /b %errorlevel%

set WINCE700=C:\WINCE700
set VC9=C:\Program Files (x86)\Microsoft Visual Studio 9.0
set PATH=%WINCE700%\sdk\bin\i386;%WINCE700%\sdk\bin\i386\arm;%PATH%

nmake /nologo %*
exit /b %errorlevel%
