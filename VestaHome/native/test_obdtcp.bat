@echo off
rem Builds and runs test_obdtcp.exe (obdtcp.cpp, and obd.cpp's dialogue over it, on the PC: a fake ELM327 on the
rem loopback; VS2005 x86) in obj\; exit code: the failed checks. "build": only builds (the mutator runs it).
rem COVER=1: /Od /Zi (OpenCppCoverage, then crapper).
setlocal
set OPT=/O2
if "%COVER%"=="1" set OPT=/Od /Zi
if "%VS8%"=="" set VS8=C:\Program Files (x86)\Microsoft Visual Studio 8
set VC=%VS8%\VC
set PATH=%VS8%\Common7\IDE;%VC%\bin;%PATH%
cd /d "%~dp0"
set CORE=%~dp0..\..\..\VestaCore
if not exist "%CORE%\vobdgw.cpp" set CORE=%~dp0..\..\core
if not exist obj mkdir obj
"%VC%\bin\cl.exe" /nologo %OPT% /W3 /MT /TP test_obdtcp.cpp obdtcp.cpp obd.cpp obdtake.cpp obdmon.cpp btrf.cpp "%CORE%\vobdgw.cpp" "%CORE%\vobd.cpp" ^
  /Foobj\ /Fdobj\ /Feobj\test_obdtcp.exe /DUNICODE /D_UNICODE /DWIN32 /D_CRT_SECURE_NO_WARNINGS /I"%CORE%" ^
  /I"%VC%\include" /I"%VC%\PlatformSDK\Include" ^
  /link /LIBPATH:"%VC%\lib" /LIBPATH:"%VC%\PlatformSDK\Lib" ws2_32.lib user32.lib advapi32.lib kernel32.lib >obj\build_obdtcp.log || (type obj\build_obdtcp.log & exit /b 1)
if "%1"=="build" exit /b 0
obj\test_obdtcp.exe
