@echo off
rem Builds VestaHome.exe (Windows CE, ARMv4) and VestaHomePC.exe (desktop x86, for testing)
rem with Visual Studio 2005 (Smart Device support + Pocket PC 2003 SDK).
setlocal

if "%VS8%"=="" set VS8=C:\Program Files (x86)\Microsoft Visual Studio 8
set VC=%VS8%\VC
set SDK=%VS8%\SmartDevices\SDK\PocketPC2003
set PATH=%VS8%\Common7\IDE;%VC%\bin;%PATH%
set SRC=home.cpp camnav.cpp musdir.cpp netcat.cpp netlogo.cpp logoflat.cpp pngwrite.cpp netcache.cpp country.cpp video.cpp wifi.cpp wifiie.cpp ramlog.cpp inikey.cpp obd.cpp obdmon.cpp obdtcp.cpp obdtake.cpp carcan.cpp btrf.cpp dialloc.cpp drawwhy.cpp btowner.cpp plugpage.cpp plugscr.cpp saverdark.cpp wxdue.cpp trackend.cpp vidseek.cpp areasig.cpp pbcache.cpp netmirror.cpp presetpos.cpp playorder.cpp zonepart.cpp cover.cpp radiodb.cpp ..\..\VHCheck\native\pecheck.cpp ..\..\VHCheck\native\pefile.cpp wglayout.cpp wggrid.cpp carry.cpp plugwg.cpp obdwg.cpp callwin.cpp webcover.cpp camwin.cpp weather.cpp vhlog.cpp textdoc.cpp textfile.cpp skin.cpp com3.cpp eqfine.cpp updcard.cpp colorwheel.cpp saverlook.cpp wavclip.cpp lightnight.cpp canbuf.cpp sdprobe.cpp
set OUT=..\VestaHome
set BRINC=/I"..\..\third_party\bearssl-0.6\inc" /I"..\..\third_party\compat" /I"..\..\third_party\tjpgd"
rem TJpgDec (photos): C, compiled on its own (/TC)
set JPG=..\..\third_party\tjpgd\tjpgd.c
rem VestaCore (shared with OSMapsCE): a working copy of the VestaCore repo next to this repo if there is one
rem (development: its latest code), otherwise the submodule core\ (a clone from GitHub)
set CORE=%~dp0..\..\..\VestaCore
if not exist "%CORE%\vgps.cpp" set CORE=%~dp0..\..\core
if not exist "%CORE%\vgps.cpp" goto nocore
echo === VestaCore: %CORE%
set SRC=%SRC% "%CORE%\vgps.cpp" "%CORE%\vservice.cpp" "%CORE%\vnumpad.cpp" "%CORE%\vlogdir.cpp" "%CORE%\vlogfile.cpp" "%CORE%\vtask.cpp" "%CORE%\vnight.cpp" "%CORE%\vkeys.cpp" "%CORE%\vfavs.cpp" "%CORE%\vhttp.cpp" "%CORE%\vhap.cpp" "%CORE%\vnav.cpp" "%CORE%\vfont.cpp" "%CORE%\vjson.cpp" "%CORE%\vlicense.cpp" "%CORE%\vsecret.cpp" "%CORE%\vrvc.cpp" "%CORE%\vtouch.cpp" "%CORE%\vupdate.cpp" "%CORE%\veq.cpp" "%CORE%\vpic.cpp" "%CORE%\vtheme.cpp" "%CORE%\vkbd.cpp" "%CORE%\vcan3.cpp" "%CORE%\vcan3shm.cpp" "%CORE%\vappwait.cpp" "%CORE%\vobd.cpp" "%CORE%\vobdgw.cpp" "%CORE%\vclip.cpp" "%CORE%\vring.cpp"
set BRINC=%BRINC% /I"%CORE%" /I"."
rem the modem's operators' presets (Settings -> Network): VestaModem's mdm.cpp (its tests: VestaModem\native)
set SRC=%SRC% "%~dp0..\..\VestaModem\native\mdm.cpp"
set BRINC=%BRINC% /I"%~dp0..\..\VestaModem\native"

cd /d "%~dp0"
if not exist obj\arm mkdir obj\arm
if not exist obj\pc  mkdir obj\pc
if not exist "%OUT%" mkdir "%OUT%"
if exist obj\bearssl_arm.lib if exist obj\bearssl_pc.lib goto bearssl_ok
call build_bearssl.bat
if errorlevel 1 goto fail
:bearssl_ok

rem the started program's window (VestaCore vappwait): its test first
call "%CORE%\test_vappwait.bat"
if errorlevel 1 goto fail
rem an add-on screen's pages and full-text window (plugscr.h)
call "%~dp0test_plugscr.bat"
if errorlevel 1 goto fail
rem the OBD answers into the car's values, the CAN module's first (obdtake.h, carcan.h)
call "%~dp0test_obdtake.bat"
if errorlevel 1 goto fail
call "%~dp0test_carcan.bat"
if errorlevel 1 goto fail
rem the OBD2 adapter's page: its state, the adapters' names
call "%~dp0test_obdpage.bat"
if errorlevel 1 goto fail
rem the rear camera a moment late, the warnings' window (camdelay.h, alertpop.h)
call "%~dp0test_camdelay.bat"
if errorlevel 1 goto fail
call "%~dp0test_alertpop.bat"
if errorlevel 1 goto fail
call "%~dp0test_soundpage.bat"
if errorlevel 1 goto fail
call "%~dp0test_wavclip.bat"
if errorlevel 1 goto fail
call "%~dp0test_lightnight.bat"
if errorlevel 1 goto fail
call "%~dp0test_canbuf.bat"
if errorlevel 1 goto fail
call "%~dp0test_sdprobe.bat"
if errorlevel 1 goto fail
call "%~dp0test_volchan.bat"
if errorlevel 1 goto fail
call "%~dp0test_instwait.bat"
if errorlevel 1 goto fail
call "%~dp0test_carry.bat"
if errorlevel 1 goto fail
if errorlevel 1 goto fail

rem the build of the day (the version 1.2.261128, then 1.2.261128.2 when the code changed the same day):
rem obj\vh_buildno.h for vh_draw.inc; the state in obj\buildno.txt
python ..\..\tools\vh_buildno.py obj\buildno.txt obj\vh_buildno.h . "%CORE%" ..\..\VHCheck\native ..\..\VestaModem\native ..\..\VestaStub\native
if errorlevel 1 goto fail

echo === icon (app.rc, same .res for both builds)
rc /fo obj\app.res app.rc
if errorlevel 1 goto fail

echo === ARM (Windows CE)
"%VC%\ce\bin\x86_arm\cl.exe" /nologo /O2 /W3 /GS- /TP /c %SRC% /Foobj\arm\ ^
  /DUNICODE /D_UNICODE /DUNDER_CE=0x420 /D_WIN32_WCE=0x420 /DWINCE /DARM /D_ARM_ /DARMV4 /DNDEBUG ^
  /I"%SDK%\Include" /I"%VC%\ce\include" %BRINC%
if errorlevel 1 goto fail
"%VC%\ce\bin\x86_arm\cl.exe" /nologo /O2 /W3 /GS- /TC /c %JPG% /Foobj\arm\ ^
  /DUNDER_CE=0x420 /D_WIN32_WCE=0x420 /DWINCE /DARM /D_ARM_ /DARMV4 /DNDEBUG /I"%SDK%\Include" /I"%VC%\ce\include"
if errorlevel 1 goto fail
"%VC%\ce\bin\x86_arm\link.exe" /nologo /SUBSYSTEM:WINDOWSCE,4.20 /MACHINE:ARM /OUT:"%OUT%\VestaHome.exe" ^
  obj\arm\*.obj obj\app.res obj\bearssl_arm.lib /LIBPATH:"%SDK%\Lib\armv4" /LIBPATH:"%VC%\ce\lib\armv4" ^
  coredll.lib corelibc.lib ws2.lib /NODEFAULTLIB:oldnames.lib /NODEFAULTLIB:advapi32.lib
if errorlevel 1 goto fail

echo === x86 (desktop test build)
rem (the PC only: GpsSim's lines for the demo head unit's drive, vh_demo.inc)
"%VC%\bin\cl.exe" /nologo /O2 /W3 /MT /TP /c %SRC% ..\..\GpsSim\native\simnmea.cpp /Foobj\pc\ ^
  /DUNICODE /D_UNICODE /DWIN32 /DNDEBUG /D_CRT_SECURE_NO_WARNINGS ^
  /I"%VC%\include" /I"%VC%\PlatformSDK\Include" %BRINC%
if errorlevel 1 goto fail
"%VC%\bin\cl.exe" /nologo /O2 /W3 /MT /TC /c %JPG% /Foobj\pc\ /DWIN32 /DNDEBUG /D_CRT_SECURE_NO_WARNINGS ^
  /I"%VC%\include" /I"%VC%\PlatformSDK\Include"
if errorlevel 1 goto fail
"%VC%\bin\link.exe" /nologo /SUBSYSTEM:WINDOWS /OUT:"%OUT%\VestaHomePC.exe" obj\pc\*.obj obj\app.res obj\bearssl_pc.lib ^
  /LIBPATH:"%VC%\lib" /LIBPATH:"%VC%\PlatformSDK\Lib" user32.lib gdi32.lib kernel32.lib shell32.lib ws2_32.lib winmm.lib
if errorlevel 1 goto fail

echo === OK
exit /b 0
:nocore
echo === VestaCore not found: git submodule update --init (core\) or the sibling repo ..\..\..\VestaCore
exit /b 1
:fail
echo === BUILD FAILED
exit /b 1
