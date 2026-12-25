"""bootloader.py - PyInstaller with its bootloader (the exe's own code) compiled here, not the ready one from its package:
the ready one is in every PyInstaller program, malware too, and Windows Defender's guesses (Wacatac...!ml) hit it (a
user's PC, 2026-12-25). Prints the folder for PYTHONPATH: work\\pyinstaller-<version>, made once per version from the
sources on PyPI (their SHA-256 checked). Needs a Visual Studio 2017 or later with C++ (vswhere finds it).
"""
import hashlib
import io
import json
import os
import subprocess
import sys
import tarfile
import urllib.request
from importlib.metadata import version

WORK = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'work')
VSWHERE = os.path.join(os.environ.get('ProgramFiles(x86)', ''), 'Microsoft Visual Studio', 'Installer', 'vswhere.exe')


def newest(entries):
    """The latest Visual Studio with C++ of vswhere's list, as waf names it: 'msvc 16.11'."""
    got = [tuple(int(n) for n in e['installationVersion'].split('.')[:2]) for e in entries]
    if not got:
        sys.exit('no Visual Studio 2017+ with C++ (the bootloader needs it)')
    return 'msvc %d.%d' % max(got)


def sources(ver):
    """PyInstaller's sources from PyPI, as published (the hash checked)."""
    with urllib.request.urlopen('https://pypi.org/pypi/pyinstaller/%s/json' % ver) as f:
        files = json.load(f)['urls']
    one = next(x for x in files if x['packagetype'] == 'sdist')
    with urllib.request.urlopen(one['url']) as f:
        data = f.read()
    if hashlib.sha256(data).hexdigest() != one['digests']['sha256']:
        sys.exit('PyInstaller\'s sources: a wrong hash')
    return data


def main():
    ver = version('pyinstaller')
    home = os.path.join(WORK, 'pyinstaller-' + ver)
    if not os.path.isfile(os.path.join(home, 'PyInstaller', 'bootloader', 'Windows-64bit-intel', 'runw.exe')):
        vs = subprocess.check_output([VSWHERE, '-products', '*', '-format', 'json', '-utf8', '-requires',
                                      'Microsoft.VisualStudio.Component.VC.Tools.x86.x64'])
        with tarfile.open(fileobj=io.BytesIO(sources(ver))) as t:
            t.extractall(WORK, filter='data')
        env = {k: v for k, v in os.environ.items() if k != 'VS80COMNTOOLS'}   # (waf took the old VS2005 by it)
        subprocess.run([sys.executable, 'waf', 'distclean', 'all', '--msvc_version=' + newest(json.loads(vs))],
                       cwd=os.path.join(home, 'bootloader'), env=env, check=True, stdout=sys.stderr)
    print(home)


if __name__ == '__main__':
    main()
