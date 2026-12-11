@echo off
rem Builds and runs test_com3.exe (com3.cpp on the PC with VestaCore's vcan3 and vcan3shm; the log: vhlog.cpp, off) in obj\;
rem exit code: the failed checks. "build": only builds (the mutator runs it). COVER=1: /Od /Zi (OpenCppCoverage).
setlocal
set OPT=/O2
if "%COVER%"=="1" set OPT=/Od /Zi
if "%VS8%"=="" set VS8=C:\Program Files (x86)\Microsoft Visual Studio 8
set VC=%VS8%\VC
set PATH=%VS8%\Common7\IDE;%VC%\bin;%PATH%
cd /d "%~dp0"
set CORE=%~dp0..\..\..\VestaCore
if not exist "%CORE%\vlogdir.cpp" set CORE=%~dp0..\..\core
if not exist obj mkdir obj
"%VC%\bin\cl.exe" /nologo %OPT% /W3 /MT /TP test_com3.cpp com3.cpp vhlog.cpp "%CORE%\vlogdir.cpp" "%CORE%\vlogfile.cpp" "%CORE%\vcan3.cpp" "%CORE%\vcan3shm.cpp" /Foobj\ /Fdobj\ /Feobj\test_com3.exe ^
  /DUNICODE /D_UNICODE /DWIN32 /D_CRT_SECURE_NO_WARNINGS /I"%CORE%" /I"%VC%\include" /I"%VC%\PlatformSDK\Include" ^
  /link /LIBPATH:"%VC%\lib" /LIBPATH:"%VC%\PlatformSDK\Lib" kernel32.lib advapi32.lib user32.lib >obj\build_com3.log || (type obj\build_com3.log & exit /b 1)
if "%1"=="build" exit /b 0
obj\test_com3.exe
