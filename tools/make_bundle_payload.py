#!/usr/bin/env python3
"""make_bundle_payload.py - the set from the card (the user 2026-12-04): VestaHome with OSMapsCE, the user widgets'
examples, the radio logos, the add-ons VestaAuto and VestaTrip, VestaFiles with VestaNote - put together from the
repos' build output folders into <out>\\VestaBundle\\ as the PC program (OSMapsCE offline\\maps_app.py) writes it onto
the card: bundle.txt (SPIPower/install/bundle.h reads it: version=, part=, file=<crc32> <size> <where>, app=), each file
at VestaBundle\\<where>, and VestaHomeInstall.exe + .sig (its boot job installs VestaHome, then the parts).

A file missing from a build stops it (a set is all there or not made). The set's version: the day and 4 hex digits of
its contents - another file, another version (VestaHome offers a set until its version is installed).

Usage: python VestaHome/tools/make_bundle_payload.py <out>   (build every program first, the installer last)
"""
import os
import shutil
import sys
import time
import zlib

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..'))
VH = os.path.join(ROOT, 'VestaHome', 'VestaHome')
VHC = 'ResidentFlash\\VHContent\\'
THEMES = os.path.join(VH, 'themes')   # VestaHome's themes: a folder each (its user_skin.ini and pictures)


def theme_names(folder):
    """The themes there: its folders with a user_skin.ini."""
    return tuple(sorted((n for n in os.listdir(folder) if os.path.isfile(os.path.join(folder, n, 'user_skin.ini'))),
                        key=str.lower)) if os.path.isdir(folder) else ()


# (part id, ((source folder, where on the unit, (names: files or folders))...)); the ids' titles: the installer's
# BundlePartTitle
PARTS = (
    # the themes (the user 2026-12-05): VHContent\\Skin\\<theme>, picked in the PC program or VestaHome's "Тема"
    ('themes', ((THEMES, VHC + 'Skin', theme_names(THEMES)),)),
    # the boot animation (VestaStub's bootvid.h), with the car maker's emblem: in the set for everyone, a part one can
    # leave out (the user 2026-12-23); the file is not in the repo
    ('bootvideo', ((os.path.join(ROOT, 'VestaHome_extra', 'skin', 'bootanim'), VHC.rstrip('\\'), ('boot.mpg',)),)),
    ('widgets', ((os.path.join(VH, 'VestaWidgets'), VHC + 'VHWidgets',
                  ('README.txt', 'demo.ini', 'demo.txt', 'navi.ini', 'navi.mscr', 'probki.ini', 'assistant.ini')),)),
    ('radiologos', ((os.path.join(VH, 'VestaHome', 'VHContent'), VHC.rstrip('\\'), ('RadioLogos',)),)),
    ('vestaauto', ((os.path.join(ROOT, 'VestaAuto', 'VestaAuto'), VHC + 'VHPlugins\\VestaAuto', ('VestaAuto.exe',)),
                   # its Android Auto session's certificate and key (aasdk's; VestaAuto\tools\get_cert.py)
                   (os.path.join(ROOT, 'VestaAuto', 'tools'), VHC + 'VHPlugins\\VestaAuto', ('hu_cert.pem', 'hu_key.pem')))),
    ('vestatrip', ((os.path.join(ROOT, 'VestaTrip', 'VestaTrip'), VHC + 'VHPlugins\\VestaTrip', ('VestaTrip.exe', 'car')),)),
    ('osmapsce', ((os.path.join(ROOT, 'OSMapsCE', 'OSMapsCE'), 'SDMMC\\OSMapsCE',
                   ('OSMapsCE.exe', 'Images', 'Fonts', 'Lang', 'Voice')),)),
    ('vestafiles', ((os.path.join(ROOT, 'VestaFiles', 'VestaFiles'), 'SDMMC\\VestaFiles',
                     ('VestaFiles.exe', 'VestaNote.exe', 'Skin')),)),
    # the game (the user 2026-12-19: «игру в VH setup добавь»)
    ('citychase', ((os.path.join(ROOT, 'CityChase', 'CityChase'), 'SDMMC\\CityChase',
                    ('CityChase.exe', 'demo.vtp', 'demo_speedcam.txt', 'Sounds')),)),
    # the games, the emulator, the music, Yandex maps (the user 2026-12-21: «в VHS добавь игры и эмулятор, а так же
    # YaMapsCE», «про бумбокс тоже не забудь»). DoomCE: Freedoom's WADs (free; no commercial WAD), its source (GPL-3:
    # DoomCE-src.zip beside the exe); RetroCE: an add-on with RetroMD.exe (Sega) and its gamepad driver, its source and
    # licences (PicoDrive's wants the source with the program); BoomboxCE: an add-on with BASS (open on GitHub);
    # YaMapsCE: the finished map app (no key needed)
    ('doomce', ((os.path.join(ROOT, 'DoomCE', 'DoomCE'), 'SDMMC\\DoomCE',
                 ('DoomCE.exe', 'freedoom1.wad', 'freedoom2.wad', 'FREEDOOM-COPYING.txt', 'FREEDOOM-CREDITS.txt',
                  'LICENSE.txt', 'DoomCE-src.zip')),)),
    ('retroce', ((os.path.join(ROOT, 'RetroCE', 'RetroCE'), VHC + 'VHPlugins\\RetroCE',
                  ('RetroCE.exe', 'RetroMD.exe', 'VestaPad.dll', 'LICENSE.txt', 'LICENSE-MIT.txt',
                   'COPYING-PicoDrive.txt', 'RetroCE-src.zip')),
                 # its free test games on the memory card (the user 2026-12-21: «чтоб люди понимали куда класть ромы»):
                 # ROMs\\NES, ROMs\\SEGA and the README with their licences and sources (the PC's saves left out)
                 (os.path.join(ROOT, 'RetroCE', 'RetroCE', 'ROMs'), 'SDMemory\\ROMs', ('README.txt',)),
                 (os.path.join(ROOT, 'RetroCE', 'RetroCE', 'ROMs', 'NES'), 'SDMemory\\ROMs\\NES', ('240pee.nes', 'thwaite.nes', 'nova.nes')),
                 (os.path.join(ROOT, 'RetroCE', 'RetroCE', 'ROMs', 'SEGA'), 'SDMemory\\ROMs\\SEGA',
                  ('240pSuite.bin', 'minesweeper.bin', 'paper-io.bin', 'dragon_blaster.sms')))),
    ('boomboxce', ((os.path.join(ROOT, 'BoomboxCE', 'BoomboxCE'), VHC + 'VHPlugins\\BoomboxCE', ('BoomboxCE.exe', 'Skin')),
                   (os.path.join(ROOT, 'BoomboxCE', 'third_party', 'bass-ce'), VHC + 'VHPlugins\\BoomboxCE\\bass',
                    ('bass.dll', 'bass_aac.dll', 'bassflac.dll', 'bassalac.dll', 'bassopus.dll', 'basswv.dll',
                     'bass_mpc.dll', 'tags.dll')))),
    ('yamapsce', ((os.path.join(ROOT, 'YaMaps', 'YaMapsCE'), 'SDMMC\\YaMapsCE', ('YaMapsCE.exe', 'Images')),)),
)
# the shortcuts in VestaHome's "Программы" (the installer adds the ones whose exe is there and not listed yet)
APPS = ['OSM карты | \\SDMMC\\OSMapsCE\\OSMapsCE.exe', 'Файлы | \\SDMMC\\VestaFiles\\VestaFiles.exe',
        'Блокнот | \\SDMMC\\VestaFiles\\VestaNote.exe', 'CityGuide | \\SDMMC\\Navi\\CityGuide\\CityGuideCE.exe',
        'CityChase | \\SDMMC\\CityChase\\CityChase.exe', 'DOOM | \\SDMMC\\DoomCE\\DoomCE.exe',
        'Яндекс карты | \\SDMMC\\YaMapsCE\\YaMapsCE.exe']
INSTALLER = os.path.join(ROOT, 'VestaHome', 'SPIPower', 'out')


class Missing(Exception):
    pass


def walk(src, where):
    if os.path.isfile(src):
        return [(src, where)]
    if not os.path.isdir(src):
        raise Missing('not built: %s' % src)
    got = []
    for name in sorted(os.listdir(src)):
        got += walk(os.path.join(src, name), where + '\\' + name)
    if not got:
        raise Missing('empty: %s' % src)
    return got


def collect(entries):
    """[(source path, where on the unit)] of every file of the entries, folders walked, sorted by where."""
    got = []
    for src_dir, where, names in entries:
        for name in names:
            got += walk(os.path.join(src_dir, name), where + '\\' + name)
    return sorted(got, key=lambda f: f[1].lower())


def bundle_text(version, parts, apps):
    """parts: [(id, [(crc, size, where)])]."""
    lines = ['# VestaHome: the set from the card (VestaHome/tools/make_bundle_payload.py)', 'version=' + version]
    for part, files in parts:
        lines.append('part=' + part)
        lines += ['file=%08x %d %s' % f for f in files]
    lines += ['app=' + a for a in apps]
    return '\r\n'.join(lines) + '\r\n'


def set_version(parts, day):
    return '%s-%04x' % (day, zlib.crc32(repr(parts).encode()) & 0xFFFF)


def make(out, parts=PARTS, apps=APPS, installer=INSTALLER, day=None):
    """<out>\\VestaBundle\\ made anew; its version."""
    inst = [os.path.join(installer, n) for n in ('VestaHomeInstall.exe', 'VestaHomeInstall.sig')]
    for p in inst:
        if not os.path.isfile(p):
            raise Missing('not built: %s' % p)
    listed = [(part, collect(entries)) for part, entries in parts]
    b = os.path.join(out, 'VestaBundle')
    shutil.rmtree(b, ignore_errors=True)
    lines = []
    for part, files in listed:
        lines.append((part, []))
        for src, where in files:
            dst = os.path.join(b, *where.split('\\'))
            os.makedirs(os.path.dirname(dst), exist_ok=True)
            shutil.copyfile(src, dst)
            with open(dst, 'rb') as f:   # (as written; the set's files are small)
                data = f.read()
            lines[-1][1].append((zlib.crc32(data) & 0xFFFFFFFF, len(data), where))
    version = set_version(lines, day or time.strftime('%y%m%d'))
    with open(os.path.join(b, 'bundle.txt'), 'w', encoding='utf-8', newline='') as f:
        f.write(bundle_text(version, lines, apps))
    for p in inst:
        shutil.copyfile(p, os.path.join(b, os.path.basename(p)))
    return version


def main(argv):
    if len(argv) != 2:
        print(__doc__)
        return 2
    try:
        version = make(argv[1])
    except Missing as e:
        print('make_bundle_payload: %s' % e)
        return 1
    print('make_bundle_payload: set %s in %s' % (version, os.path.join(argv[1], 'VestaBundle')))
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv))
