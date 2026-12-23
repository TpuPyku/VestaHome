#!/usr/bin/env python3
"""Lay out <root>\\Tests: the files to try on the head unit.

    Tests\\SDCard\\<App>\\      ->  a memory card: \\SDMemory\\<App>\\ (the external one) by default
    Tests\\ResidentFlash\\...  ->  \\ResidentFlash\\... (the built-in partition: VHContent, VestaHome's widgets and add-ons)

The repositories stay as they are: each build.bat still writes into its own output folder, and this script copies
the CE exe and what it needs from there. PC builds, *.ini (API keys), logs, caches and test tracks are not copied.
SDCard\\SafeMode, SDCard\\SPIPower_rescue and SDCard\\Updater hold files for the ROOT of the card, not a folder (see
Tests\\README.md). The SPIPower set is laid out by VestaHome/SPIPower/tools/make_deploy.py (md5-checked), called from here.
Everything in Tests is generated: the old places are removed, nothing is kept by hand.

Usage: python VestaHome/tools/make_tests.py
"""
import importlib.util
import os
import shutil
import subprocess
import sys

ROOT  = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..'))
TESTS = os.path.join(ROOT, 'Tests')
V     = os.path.join(ROOT, 'VestaHome')
VL    = os.path.join(ROOT, 'VestaLaunch')   # its own repo since 2026-10-13, with LaunchInstall

# (source folder, Tests subfolder, (entries)); an entry is a file or folder name in the source folder,
# or (source name, name in Tests).
PLAN = (
    (os.path.join(ROOT, 'OSMapsCE', 'OSMapsCE'), r'SDCard\OSMapsCE',
        ('OSMapsCE.exe', 'Images', 'Fonts', 'Lang', 'Voice')),   # toolhelp.dll: the firmware's own (\Windows) is used; Fonts: Golos (OFL); Voice: the prompts
    # VHCheck: the unit's facts before VestaHome moves to the stub alone (2026-11-20): stock firmware and CAN panel
    (os.path.join(ROOT, 'VestaHome', 'VHCheck', 'VHCheck'), r'SDCard\VHCheck', ('VHCheck.exe',)),
    # VestaDbg: the debug agent for the unit on the desk, vdbg.py on the PC (VestaHome_extra, 2026-12-20); its key
    # VestaDbg.key is the user's own (vdbg.py makekey): never here
    (os.path.join(ROOT, 'VestaHome_extra', 'VestaDbg', 'VestaDbg'), r'SDCard\VestaDbg', ('VestaDbg.exe',)),
    # VestaFiles: the file manager + VestaNote, its text editor (its own closed repo, the user 2026-11-27); fonts and colours from VestaHome's folder
    (os.path.join(ROOT, 'VestaFiles', 'VestaFiles'), r'SDCard\VestaFiles', ('VestaFiles.exe', 'VestaNote.exe', 'Skin')),
    # VestaHome is installed by VestaHomeInstall (SDCard\VestaHomeInstall, from make_deploy.py), VestaLaunch by LaunchInstall
    # short audio / video files and photos to try VestaHome's players and photo viewer on (make_testmedia.py)
    (os.path.join(V, 'VestaHome', 'VestaHome'), r'SDCard',
        ('TestMedia',)),
    # the FM stations by the city and their logos (make_radio.py; the user 2026-11-19: a set of its own, not in the
    # installer - the logos are the stations'; in VestaHome's content, VHContent)
    (os.path.join(V, 'VestaHome', 'VestaHome', 'VHContent'), r'ResidentFlash\VHContent',
        ('RadioLogos',)),
    # VestaHome's themes, a folder each (the user 2026-12-05; picked in "Настройки -> Экран -> Тема")
    (os.path.join(V, 'VestaHome', 'themes'), r'ResidentFlash\VHContent\Skin',
        ('Blue Mist',)),
    # the boot animation (VestaStub bootvid.h; the user 2026-12-23): with the car maker's emblem - not in the repo
    (os.path.join(ROOT, 'VestaHome_extra', 'skin', 'bootanim'), r'ResidentFlash\VHContent', ('boot.mpg',)),
    # the user widgets' examples and their guide (VestaHome reads \ResidentFlash\VHContent\VHWidgets\*.ini)
    (os.path.join(V, 'VestaHome', 'VestaWidgets'), r'ResidentFlash\VHContent\VHWidgets',
        ('README.txt', 'demo.ini', 'demo.txt', 'navi.ini', 'navi.mscr', 'probki.ini', 'assistant.ini')),
    (os.path.join(VL, 'LaunchInstall', 'LaunchInstall'), r'SDCard\LaunchInstall',
        ('LaunchInstall.exe',)),
    # the installers through the stock shell's "Navigation" (it runs exactly \SDMemory\UPDATE\Updater.exe): the
    # CONTENTS of SDCard\Updater go to the card's root. Updater.exe + MortScript.exe + mortzip.dll - CityGuide's
    # MortScript (third-party, MAIN\UPDATE), the script ours (VestaHome\Updater\Updater.mscr)
    (os.path.join(ROOT, 'MAIN', 'UPDATE'), r'SDCard\Updater\UPDATE',
        ('Updater.exe', 'MortScript.exe', 'mortzip.dll')),
    (os.path.join(V, 'Updater'), r'SDCard\Updater\UPDATE',
        ('Updater.mscr',)),
    (os.path.join(V, 'SPIPower', 'out'), r'SDCard\Updater\UPDATE',
        ('VestaHomeInstall.exe',)),
    (os.path.join(VL, 'LaunchInstall', 'LaunchInstall'), r'SDCard\Updater\UPDATE',
        ('LaunchInstall.exe',)),
    # the add-on "Android Auto" (its own repo VestaAuto; in place of the sample add-on - the user 2026-11-13):
    # VestaHome starts VHContent\VHPlugins\<Name>\<Name>.exe; its test media (make_media.py) on the card
    (os.path.join(ROOT, 'VestaAuto', 'VestaAuto'), r'ResidentFlash\VHContent\VHPlugins\VestaAuto',
        ('VestaAuto.exe',)),
    # its Android Auto session's certificate and key (aasdk's, VestaAuto\tools\get_cert.py; not in any repo)
    (os.path.join(ROOT, 'VestaAuto', 'tools'), r'ResidentFlash\VHContent\VHPlugins\VestaAuto',
        ('hu_cert.pem', 'hu_key.pem')),
    # the add-on "Умный дом" (its own closed repo VestaSmartHome, MQTT - the user 2026-11-16)
    (os.path.join(ROOT, 'VestaSmartHome', 'VestaSmartHome'), r'ResidentFlash\VHContent\VHPlugins\VestaSmartHome',
        ('VestaSmartHome.exe',)),
    # the add-on "Бортовой компьютер" (its own closed repo VestaTrip, CAN through VestaCore vcan3shm - the user
    # 2026-11-30); car\: its car's pictures (*.vcp, its tools\make_car.py - the user 2026-12-02)
    (os.path.join(ROOT, 'VestaTrip', 'VestaTrip'), r'ResidentFlash\VHContent\VHPlugins\VestaTrip',
        ('VestaTrip.exe', 'car')),
    # CityChase: a GTA2-style chase on the OSMapsCE maps (its own local repo, not a release yet - 2026-12-19); its demo
    # map and speed cameras, its recorded sounds (Sounds) beside the exe (no boot.txt, logs, ini, bench files)
    (os.path.join(ROOT, 'CityChase', 'CityChase'), r'SDCard\CityChase',
        ('CityChase.exe', 'demo.vtp', 'demo_speedcam.txt', 'Sounds')),
    # DoomCE: DOOM steered like CityChase (its own local repo, GPL-3, not a release yet - 2026-12-20); Freedoom's two
    # WADs (DoomCE\tools\get_freedoom.py) and their licence beside the exe; the shareware DOOM
    # (doom1.wad v1.9, DoomCE\tools\get_doom1.py: only the test copy, not in git) (no ini, logs, cfg, savegame)
    (os.path.join(ROOT, 'DoomCE', 'DoomCE'), r'SDCard\DoomCE',
        ('DoomCE.exe', 'freedoom1.wad', 'freedoom2.wad', 'FREEDOOM-COPYING.txt', 'FREEDOOM-CREDITS.txt',
         'doom1.wad')),
    # BoomboxCE: the open music player (its own local repo, 2026-12-19; VestaHome's add-on when it runs - started by
    # hand from the card); its icons, and BASS for CE (ARM) from its third_party into bass\ beside it
    (os.path.join(ROOT, 'BoomboxCE', 'BoomboxCE'), r'SDCard\BoomboxCE', ('BoomboxCE.exe', 'Skin')),
    (os.path.join(ROOT, 'BoomboxCE', 'third_party', 'bass-ce'), r'SDCard\BoomboxCE\bass',
        ('bass.dll', 'bass_aac.dll', 'bassflac.dll', 'bassalac.dll', 'bassopus.dll', 'basswv.dll', 'bass_mpc.dll',
         'tags.dll')),
    # RetroCE: NES and Sega games, a VestaHome add-on, with RetroMD.exe - the Sega part (PicoDrive, non-commercial
    # licence: a separate exe) and VestaPad.dll - its USB gamepad driver (its own local repo, not a release yet -
    # 2026-12-20); the free homebrew test ROMs (RetroCE\tools\get_roms.py, not in git) go to the card's ROMs folder,
    # where RetroCE looks for the player's own games (no ini, logs, saves)
    (os.path.join(ROOT, 'RetroCE', 'RetroCE'), r'ResidentFlash\VHContent\VHPlugins\RetroCE',
        ('RetroCE.exe', 'RetroMD.exe', 'VestaPad.dll')),
    (os.path.join(ROOT, 'RetroCE', 'RetroCE', 'ROMs'), r'SDCard\ROMs', ('README.txt',)),
    (os.path.join(ROOT, 'RetroCE', 'RetroCE', 'ROMs', 'NES'), r'SDCard\ROMs\NES', ('240pee.nes', 'thwaite.nes', 'nova.nes')),
    (os.path.join(ROOT, 'RetroCE', 'RetroCE', 'ROMs', 'SEGA'), r'SDCard\ROMs\SEGA',
        ('240pSuite.bin', 'minesweeper.bin', 'paper-io.bin', 'dragon_blaster.sms')),
)


def copy(src, dst):
    if os.path.isdir(src):
        for name in os.listdir(src):
            copy(os.path.join(src, name), os.path.join(dst, name))
        return 0
    os.makedirs(os.path.dirname(dst), exist_ok=True)
    shutil.copy2(src, dst)
    return os.path.getsize(dst)


# places of Tests no longer made: removed, so the folder has no stale copies (the user 2026-11-06: one SDCard for the
# two cards; gone with them: GpsGate 2.0 - an old GPS test, MAIN has it; YaMapsCE - finished, its archive in build\;
# VestaLaunch - inside LaunchInstall)
RETIRED = (r'SDMMC', r'SDMemory', r'StorageFlash', r'USBDevice', r'SDCard\VestaWidgets', r'ResidentFlash\VestaHome',
           r'ResidentFlash\VHContent\VHPlugins\Sample',
           r'SDCard\VestaAuto',     # (the video probe's media: VestaAuto 0.6 shows the phone, no probe - the user 2026-11-15)
           r'SDCard\TetherProbe',   # (VestaHome registers the phone's driver itself - the user 2026-11-15)
           r'SDCard\HuCheck',       # (renamed VHCheck - the user 2026-11-20)
           # (the repo public - the user 2026-11-23: the probes and GpsSim out of it, kept outside, VestaHome_extra)
           r'SDCard\GpsSim', r'SDCard\UartProbe', r'SDCard\McuProbe')


def main():
    for sub in RETIRED:
        old = os.path.join(TESTS, sub)
        if os.path.isdir(old):
            shutil.rmtree(old)
            print('removed (retired): %s' % sub)
    if not os.path.isdir(os.path.join(V, 'VestaHome', 'VestaHome', 'TestMedia')):   # generated once (needs ffmpeg)
        subprocess.call([sys.executable, os.path.join(V, 'tools', 'make_testmedia.py')])
    for src_dir, sub, entries in PLAN:
        print('[%s]' % sub)
        for e in entries:
            name, to = e if isinstance(e, tuple) else (e, e)
            src = os.path.join(src_dir, name)
            if not os.path.exists(src):
                print('  SKIPPED, not built: %s' % src)
                continue
            dst = os.path.join(TESTS, sub, to)
            if os.path.isdir(src) and os.path.isdir(dst):   # a mirror: files gone from the build (then.wav) go here too
                shutil.rmtree(dst)
            size = copy(src, dst)
            print('  %-32s %s' % (to + ('\\' if os.path.isdir(src) else ''), size or ''))
    print()
    spec = importlib.util.spec_from_file_location(
        'make_deploy', os.path.join(V, 'SPIPower', 'tools', 'make_deploy.py'))
    md = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(md)
    md.main(TESTS)
    shutil.copy2(os.path.join(V, 'tools', 'tests_README.md'), os.path.join(TESTS, 'README.md'))
    print('done: %s' % TESTS)


if __name__ == '__main__':
    sys.exit(main())
