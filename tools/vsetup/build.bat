@echo off
rem VestaHome-Setup (vsetup.py) for users without Python: app\VestaHome-Setup\ with the exe and the set inside, zipped.
rem The set: make_bundle_payload.py from the build output folders (build every program and VestaHomeInstall first).
rem The maps loader's code (maps_app.py) from the sibling repo OSMapsCE\offline. A folder, not one file: a one-file
rem exe unpacks itself to %TEMP% at each start - what Windows Defender takes for malware; no UPX for the same reason.
rem The icon: make_icon.py. BoomboxCE's phone app (its APK built first): make_phone.py, its folder beside the exe.
rem Needs: pip install pyinstaller pmtiles certifi pillow pywin32
setlocal
cd /d "%~dp0"
set OFFLINE=%~dp0..\..\..\OSMapsCE\offline
if not exist "%OFFLINE%\maps_app.py" (echo no OSMapsCE\offline beside VestaHome & exit /b 1)
python -m unittest discover -p "test_*.py" || exit /b 1
python ..\make_bundle_payload.py bundle || exit /b 1
python make_icon.py >nul || exit /b 1
rem PyInstaller with its bootloader compiled here (bootloader.py: against Windows Defender's false alarms)
set PYTHONPATH=
for /f "delims=" %%i in ('python bootloader.py') do set PYTHONPATH=%%i
if "%PYTHONPATH%"=="" exit /b 1
python -m PyInstaller --noconfirm --onedir --windowed --noupx --icon "%~dp0app.ico" --name VestaHome-Setup ^
  --distpath app --workpath work\pyinstaller --specpath work\pyinstaller --paths "%OFFLINE%" ^
  --hidden-import tkinter.filedialog --hidden-import win32com.client --hidden-import pythoncom --add-data "%~dp0bundle;bundle" --add-data "%~dp0app.ico;." vsetup.py || exit /b 1
python make_phone.py app\VestaHome-Setup || exit /b 1
python -c "import shutil; shutil.make_archive('app/VestaHome-Setup', 'zip', 'app', 'VestaHome-Setup')" || exit /b 1
