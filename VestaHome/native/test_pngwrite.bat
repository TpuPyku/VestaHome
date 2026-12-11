@echo off
rem Builds and runs test_pngwrite.exe (pngwrite.cpp on the PC, read back by stb_image, VS2005 x86) in obj\;
rem exit code: the failed checks. "build": only builds (the mutator runs it). COVER=1: /Od /Zi (OpenCppCoverage).
setlocal
set OPT=/O2
if "%COVER%"=="1" set OPT=/Od /Zi
if "%VS8%"=="" set VS8=C:\Program Files (x86)\Microsoft Visual Studio 8
set VC=%VS8%\VC
set PATH=%VS8%\Common7\IDE;%VC%\bin;%PATH%
cd /d "%~dp0"
if not exist obj mkdir obj
"%VC%\bin\cl.exe" /nologo %OPT% /W3 /MT /TP test_pngwrite.cpp pngwrite.cpp /Foobj\ /Fdobj\ /Feobj\test_pngwrite.exe ^
  /DUNICODE /D_UNICODE /DWIN32 /D_CRT_SECURE_NO_WARNINGS /I"%VC%\include" /I"%VC%\PlatformSDK\Include" ^
  /link /LIBPATH:"%VC%\lib" /LIBPATH:"%VC%\PlatformSDK\Lib" kernel32.lib >obj\build_pngwrite.log || (type obj\build_pngwrite.log & exit /b 1)
if "%1"=="build" exit /b 0
obj\test_pngwrite.exe
