"""VestaHome-Setup's icon (make_icon.py): every Windows size in the .ico, the card's orange, the arrow's white."""
import os
import sys
import tempfile
import unittest

from PIL import Image

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import make_icon   # noqa: E402


class Icon(unittest.TestCase):
    def test_drawn(self):
        im = make_icon.draw(256)
        self.assertEqual(im.size, (256, 256))
        self.assertEqual(im.getpixel((0, 0))[3], 0)                    # the corner round: clear
        self.assertEqual(im.getpixel((128, 128))[:3], make_icon.ARROW)  # the arrow
        self.assertEqual(im.getpixel((70, 190))[:3], make_icon.CARD)    # the card
        self.assertEqual(im.getpixel((82, 65))[:3], make_icon.PINS)     # a contact
        self.assertEqual(im.getpixel((230, 128))[:3], make_icon.BACK)   # the square beside the card
        self.assertEqual(im.getpixel((190, 46))[:3], make_icon.BACK)    # the card's cut corner

    def test_every_size(self):
        with tempfile.TemporaryDirectory() as d:
            out = make_icon.main(os.path.join(d, 'a.ico'))
            with Image.open(out) as ico:
                self.assertEqual(sorted(ico.info['sizes']), [(n, n) for n in make_icon.SIZES])


if __name__ == '__main__':
    unittest.main()
