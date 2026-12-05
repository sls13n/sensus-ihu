@echo off
setlocal
if not defined VS_ROOT set "VS_ROOT=C:\Program Files (x86)\Microsoft Visual Studio 9.0"
if not defined SDK_ROOT set "SDK_ROOT=C:\Program Files (x86)\Windows CE Tools\SDKs\Toradex_CE700"
call "%VS_ROOT%\Common7\Tools\vsvars32.bat"
if errorlevel 1 exit /b %errorlevel%
pushd "%~dp0"
if errorlevel 1 exit /b %errorlevel%
if not exist build mkdir build
"%VS_ROOT%\VC\ce\bin\x86_arm\cl.exe" /nologo /TC /W4 /wd4054 /wd4055 /wd4115 /wd4201 /wd4214 ^
    /O1 /GS- /Gy /QRarch4T /QRthumb /QRinterwork-return ^
    /DARM /D_ARM_ /DARMV4I /DUNDER_CE=0x700 /D_WIN32_WCE=0x700 /DWINCE /DWIN32 /DUNICODE /D_UNICODE ^
    /D_CRT_SECURE_NO_DEPRECATE /I"%VS_ROOT%\VC\ce7\include" /I"%SDK_ROOT%\Include\Armv4i" ^
    /c screenshot.c /Fobuild\screenshot.obj
if errorlevel 1 goto done
"%VS_ROOT%\VC\ce\bin\x86_arm\link.exe" /nologo /MACHINE:THUMB /SUBSYSTEM:WINDOWSCE,7.00 ^
    /NODEFAULTLIB /ENTRY:mainWCRTStartup /OPT:REF /OPT:ICF ^
    /LIBPATH:"%SDK_ROOT%\Lib\ARMv4I" /LIBPATH:"%VS_ROOT%\VC\ce7\lib\armv4i" ^
    /OUT:build\screenshot.exe build\screenshot.obj coredll.lib corelibc.lib altcecrt.lib toolhelp.lib
:done
set "build_exit=%errorlevel%"
popd
exit /b %build_exit%
