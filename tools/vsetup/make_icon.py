"""VestaHome-Setup's icon (the user 2026-12-04): an SD card in VestaHome's orange with a white arrow into it - the set
written onto the card - on a dark rounded square. app.ico, all the Windows sizes; our own drawing.

    python make_icon.py [out.ico]
"""
import os
import sys

from PIL import Image, ImageDraw

HERE = os.path.dirname(os.path.abspath(__file__))
SIZES = (16, 24, 32, 48, 64, 128, 256)
BACK, CARD, PINS, ARROW = (30, 34, 41), (255, 107, 26), (30, 34, 41), (255, 255, 255)   # VestaHome's kOrange


def draw(size=256):
    """The icon at one size (drawn 4 times larger and scaled down: smooth edges)."""
    k = size * 4 / 256
    im = Image.new('RGBA', (size * 4, size * 4), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    s = lambda *v: [int(x * k) for x in v]   # noqa: E731 - the 256 px drawing's coordinates scaled
    d.rounded_rectangle(s(8, 8, 248, 248), radius=int(44 * k), fill=BACK)
    card = [(56, 36), (164, 36), (200, 72), (200, 220), (56, 220)]   # its corner cut, as an SD card's
    d.polygon([tuple(s(*p)) for p in card], fill=CARD)
    for x in (76, 100, 124, 148):                                     # the contacts
        d.rectangle(s(x, 48, x + 14, 82), fill=PINS)
    d.rectangle(s(114, 100, 142, 160), fill=ARROW)                    # the arrow down into it
    d.polygon([tuple(s(*p)) for p in ((90, 154), (166, 154), (128, 200))], fill=ARROW)
    return im.resize((size, size), Image.LANCZOS)


def main(out=os.path.join(HERE, 'app.ico')):
    draw(256).save(out, sizes=[(n, n) for n in SIZES])
    return out


if __name__ == '__main__':
    print(main(*sys.argv[1:]))
