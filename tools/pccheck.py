"""pccheck.py <new folder> "<steps>" - drives a copy of VestaHomePC.exe by messages to its window and takes screenshots.

The copy has no ini, lists or keys of the user's: the program starts with its defaults and the made-up head unit
(vh_demo.inc). Steps, separated by ";":
  t x y [seconds]          a tap, then a wait (0.8)       d x1 y1 x2 y2 [seconds]  a drag
  w seconds                a wait                         s name                   a screenshot <folder>/name.png
  i regexp                 the ini's lines that match     r                        closed and started again
The screenshots together: <folder>/all.png. Needs Pillow; Windows only.
"""
import ctypes
import os
import re
import shutil
import subprocess
import sys
import time
from ctypes import wintypes as W

SRC = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'VestaHome', 'VestaHome')
TAKEN = ('VestaHomePC.exe', 'Skin', 'Fonts', 'bass', 'apps.txt', 'radio.txt')   # nothing of the user's
CLASS = 'VestaHome_Wnd'
START_S = 7
SIZE = {'t': (2, 3), 'd': (4, 5), 'w': (1, 1), 's': (1, 1), 'i': (1, 1), 'r': (0, 0)}   # arguments, least and most


def parse(text):
    """The steps as [(letter, [arguments])]; ValueError names the wrong one."""
    steps = []
    for part in filter(None, (p.strip() for p in text.split(';'))):
        name, _, rest = part.partition(' ')
        args = [rest.strip()] if name in ('s', 'i') and rest.strip() else rest.split()
        if name not in SIZE or not SIZE[name][0] <= len(args) <= SIZE[name][1]:
            raise ValueError('a wrong step: ' + part)
        steps.append((name, args if name in ('s', 'i') else [float(a) for a in args]))
    return steps


def ini_lines(text, pattern):
    return [line for line in text.splitlines() if re.search(pattern, line)]


class App:
    def __init__(self, folder):
        self.folder = folder
        self.u, self.g = ctypes.WinDLL('user32'), ctypes.WinDLL('gdi32')
        self.u.SetProcessDPIAware()
        self.u.FindWindowW.restype = W.HWND
        self.u.PostMessageW.argtypes = [W.HWND, W.UINT, W.WPARAM, W.LPARAM]
        self.u.GetDC.restype = self.g.CreateCompatibleDC.restype = W.HDC
        self.u.GetDC.argtypes = [W.HWND]
        self.u.ReleaseDC.argtypes = [W.HWND, W.HDC]
        self.u.PrintWindow.argtypes = [W.HWND, W.HDC, W.UINT]
        self.g.CreateCompatibleDC.argtypes = self.g.DeleteDC.argtypes = [W.HDC]
        self.g.CreateCompatibleBitmap.restype = W.HBITMAP
        self.g.CreateCompatibleBitmap.argtypes = [W.HDC, ctypes.c_int, ctypes.c_int]
        self.g.SelectObject.argtypes = [W.HDC, W.HANDLE]
        self.g.DeleteObject.argtypes = [W.HANDLE]
        self.g.GetDIBits.argtypes = [W.HDC, W.HBITMAP, W.UINT, W.UINT, ctypes.c_void_p, ctypes.c_void_p, W.UINT]
        self.start()

    def start(self):
        if self.u.FindWindowW(CLASS, None):
            sys.exit('VestaHomePC is already running: close it first (this script stops only its own copy)')
        self.p = subprocess.Popen([os.path.join(self.folder, 'VestaHomePC.exe')], cwd=self.folder)
        time.sleep(START_S)
        self.h = self.u.FindWindowW(CLASS, None)
        if not self.h:
            self.stop()
            sys.exit('no window in %d s' % START_S)

    def stop(self):
        self.p.terminate()
        self.p.wait(10)

    def mouse(self, message, x, y, down):
        self.u.PostMessageW(self.h, message, down, int(y) << 16 | int(x))

    def tap(self, x, y, wait=0.8):
        self.drag(x, y, x, y, wait, 0)

    def drag(self, x1, y1, x2, y2, wait=0.8, moves=10):
        self.mouse(0x201, x1, y1, 1)
        time.sleep(0.08)
        for i in range(1, moves + 1):
            self.mouse(0x200, x1 + (x2 - x1) * i / moves, y1 + (y2 - y1) * i / moves, 1)
            time.sleep(0.02)
        self.mouse(0x202, x2, y2, 0)
        time.sleep(wait)

    def shot(self, path):
        from PIL import Image
        r = W.RECT()
        self.u.GetClientRect(W.HWND(self.h), ctypes.byref(r))
        w, h = r.right, r.bottom
        screen = self.u.GetDC(None)
        dc, bmp = self.g.CreateCompatibleDC(screen), self.g.CreateCompatibleBitmap(screen, w, h)
        old = self.g.SelectObject(dc, bmp)
        self.u.PrintWindow(self.h, dc, 3)
        self.g.SelectObject(dc, old)
        head = (W.DWORD * 10)(40, w, -h & 0xFFFFFFFF, 1 | 32 << 16)   # BITMAPINFOHEADER: top-down, 32 bits
        data = ctypes.create_string_buffer(w * h * 4)
        self.g.GetDIBits(dc, bmp, 0, h, data, head, 0)
        self.g.DeleteObject(bmp)
        self.g.DeleteDC(dc)
        self.u.ReleaseDC(None, screen)
        Image.frombuffer('RGB', (w, h), data, 'raw', 'BGRX', 0, 1).save(path)

    def ini(self, pattern):
        path = os.path.join(self.folder, 'VestaHome.ini')
        if not os.path.exists(path):
            return ['(no ini yet)']
        with open(path, encoding='utf-8-sig', errors='replace') as f:
            return ini_lines(f.read(), pattern)


def together(paths, out):
    from PIL import Image
    pics = [Image.open(p) for p in paths]
    w, h = pics[0].size
    sheet = Image.new('RGB', (w * min(2, len(pics)), h * ((len(pics) + 1) // 2)))
    for i, pic in enumerate(pics):
        sheet.paste(pic, (i % 2 * w, i // 2 * h))
    sheet.save(out)


def run(folder, steps):
    app, shots = App(folder), []
    try:
        for name, args in steps:
            if name == 't':
                app.tap(*args)
            elif name == 'd':
                app.drag(*args)
            elif name == 'w':
                time.sleep(args[0])
            elif name == 's':
                shots.append(os.path.join(folder, args[0] + '.png'))
                app.shot(shots[-1])
            elif name == 'i':
                print('ini:', *app.ini(args[0]), sep='\n  ')
            else:
                app.stop()
                app.start()
    finally:
        app.stop()
    if shots:
        together(shots, os.path.join(folder, 'all.png'))
        print('screenshots:', os.path.join(folder, 'all.png'))


def main(argv):
    if len(argv) != 3:
        sys.exit(__doc__)
    steps = parse(argv[2])
    os.makedirs(argv[1])   # a new one only: nothing of an older check stays in
    for name in TAKEN:
        src = os.path.join(SRC, name)
        if os.path.isdir(src):
            shutil.copytree(src, os.path.join(argv[1], name))
        elif os.path.exists(src):
            shutil.copy2(src, argv[1])
    run(argv[1], steps)


if __name__ == '__main__':
    main(sys.argv)
