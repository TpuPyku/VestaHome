"""Tests of make_bundle_payload.py: the set from the card (VestaBundle\\) put together from the builds."""
import os
import shutil
import sys
import tempfile
import unittest
import zlib
from unittest import mock

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import make_bundle_payload as mbp   # noqa: E402


def put(path, data):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, 'wb') as f:
        f.write(data)


class Collect(unittest.TestCase):
    def setUp(self):
        self.d = tempfile.mkdtemp()

    def tearDown(self):
        shutil.rmtree(self.d)

    def test_files_and_folders_walked_sorted(self):
        put(os.path.join(self.d, 'a.exe'), b'a')
        put(os.path.join(self.d, 'Skin', 'z.png'), b'z')
        put(os.path.join(self.d, 'Skin', 'b', 'c.png'), b'c')
        got = mbp.collect([(self.d, r'SDMMC\App', ('a.exe', 'Skin'))])
        self.assertEqual([w for _, w in got],
                         [r'SDMMC\App\a.exe', r'SDMMC\App\Skin\b\c.png', r'SDMMC\App\Skin\z.png'])
        self.assertEqual(got[0][0], os.path.join(self.d, 'a.exe'))

    def test_a_missing_file_stops_it(self):
        with self.assertRaises(mbp.Missing) as e:
            mbp.collect([(self.d, r'SDMMC\App', ('none.exe',))])
        self.assertIn('none.exe', str(e.exception))

    def test_an_empty_folder_stops_it(self):
        os.makedirs(os.path.join(self.d, 'Skin'))
        with self.assertRaises(mbp.Missing):
            mbp.collect([(self.d, r'SDMMC\App', ('Skin',))])

    def test_main_usage_and_a_missing_build(self):
        self.assertEqual(mbp.main(['make_bundle_payload.py']), 2)
        with mock.patch.object(mbp, 'make', side_effect=mbp.Missing('not built: x')):
            self.assertEqual(mbp.main(['m', self.d]), 1)
        with mock.patch.object(mbp, 'make', return_value='261204-0001'):
            self.assertEqual(mbp.main(['m', self.d]), 0)


class Text(unittest.TestCase):
    def test_the_lines_bundle_h_reads(self):
        t = mbp.bundle_text('261204-00ab', [('widgets', [(0x0a1b2c3d, 7, r'ResidentFlash\VHContent\VHWidgets\a.ini')]),
                                            ('osmapsce', [(0xff, 1, r'SDMMC\OSMapsCE\OSMapsCE.exe')])],
                            ['OSM | \\SDMMC\\OSMapsCE\\OSMapsCE.exe'])
        self.assertEqual(t.split('\r\n'), [
            '# VestaHome: the set from the card (VestaHome/tools/make_bundle_payload.py)',
            'version=261204-00ab',
            'part=widgets', 'file=0a1b2c3d 7 ResidentFlash\\VHContent\\VHWidgets\\a.ini',
            'part=osmapsce', 'file=000000ff 1 SDMMC\\OSMapsCE\\OSMapsCE.exe',
            'app=OSM | \\SDMMC\\OSMapsCE\\OSMapsCE.exe', ''])

    def test_the_version_follows_the_contents(self):
        a = [('p', [(1, 1, 'SDMMC\\OSMapsCE\\a')])]
        b = [('p', [(2, 1, 'SDMMC\\OSMapsCE\\a')])]
        va, vb = mbp.set_version(a, '261204'), mbp.set_version(b, '261204')
        self.assertNotEqual(va, vb)
        self.assertEqual(va, mbp.set_version(a, '261204'))
        self.assertRegex(va, r'^261204-[0-9a-f]{4}$')
        self.assertTrue(mbp.set_version(a, '261205').startswith('261205-'))

    def test_every_place_in_the_sets_folders(self):
        for part, entries in mbp.PARTS:
            self.assertRegex(part, r'^[a-z0-9_-]{1,30}$')
            for _, where, names in entries:
                for name in names:
                    full = where + '\\' + name
                    self.assertTrue(full.startswith(('ResidentFlash\\VHContent\\', 'SDMMC\\OSMapsCE\\',
                                                     'SDMMC\\VestaFiles\\', 'SDMMC\\CityChase\\', 'SDMMC\\DoomCE\\',
                                                     'SDMMC\\YaMapsCE\\', 'SDMemory\\ROMs\\')), full)


    def test_the_themes_a_folder_each(self):   # (the user 2026-12-05: VHContent\Skin\<theme>, picked in "Тема")
        (src, where, names), = dict(mbp.PARTS)['bootvideo']
        self.assertEqual((where, names), ('ResidentFlash\\VHContent', ('boot.mpg',)))
        (src, where, names), = dict(mbp.PARTS)['themes']
        self.assertEqual(where, 'ResidentFlash\\VHContent\\Skin')
        self.assertIn('Blue Mist', names)
        for name in names:
            self.assertTrue(os.path.isfile(os.path.join(src, name, 'user_skin.ini')), name)

    def test_a_theme_is_a_folder_with_its_skin(self):
        d = tempfile.mkdtemp()
        try:
            self.assertEqual(mbp.theme_names(os.path.join(d, 'none')), ())
            put(os.path.join(d, 'mist', 'user_skin.ini'), b'')
            put(os.path.join(d, 'Blue', 'user_skin.ini'), b'')
            put(os.path.join(d, 'empty', 'a.png'), b'')
            put(os.path.join(d, 'user_skin.ini'), b'')
            self.assertEqual(mbp.theme_names(d), ('Blue', 'mist'))
        finally:
            shutil.rmtree(d)


class Make(unittest.TestCase):
    def setUp(self):
        self.d = tempfile.mkdtemp()
        self.src = os.path.join(self.d, 'src')
        put(os.path.join(self.src, 'A.exe'), b'app a')
        put(os.path.join(self.src, 'Skin', 'i.png'), b'icon')
        put(os.path.join(self.src, 'inst', 'VestaHomeInstall.exe'), b'MZ VHINSTVER:1.3.261204.9\0')
        put(os.path.join(self.src, 'inst', 'VestaHomeInstall.sig'), b'sig')
        self.parts = (('app', ((self.src, r'SDMMC\OSMapsCE', ('A.exe', 'Skin')),)),)

    def tearDown(self):
        shutil.rmtree(self.d)

    def make(self, out):
        return mbp.make(out, self.parts, ['A | \\SDMMC\\OSMapsCE\\A.exe'], os.path.join(self.src, 'inst'), '261204')

    def test_the_set_written_and_checked(self):
        out = os.path.join(self.d, 'out')
        ver = self.make(out)
        b = os.path.join(out, 'VestaBundle')
        text = open(os.path.join(b, 'bundle.txt'), encoding='utf-8', newline='').read()
        self.assertIn('version=%s\r\n' % ver, text)
        self.assertIn('file=%08x 5 SDMMC\\OSMapsCE\\A.exe\r\n' % zlib.crc32(b'app a'), text)
        self.assertEqual(open(os.path.join(b, 'SDMMC', 'OSMapsCE', 'Skin', 'i.png'), 'rb').read(), b'icon')
        self.assertEqual(open(os.path.join(b, 'VestaHomeInstall.sig'), 'rb').read(), b'sig')
        self.assertTrue(os.path.isfile(os.path.join(b, 'VestaHomeInstall.exe')))

    def test_an_old_set_there_replaced_whole(self):
        out = os.path.join(self.d, 'out')
        put(os.path.join(out, 'VestaBundle', 'SDMMC', 'OSMapsCE', 'gone.exe'), b'old')
        self.make(out)
        self.assertFalse(os.path.exists(os.path.join(out, 'VestaBundle', 'SDMMC', 'OSMapsCE', 'gone.exe')))

    def test_no_installer_no_set(self):
        os.remove(os.path.join(self.src, 'inst', 'VestaHomeInstall.sig'))
        with self.assertRaises(mbp.Missing):
            self.make(os.path.join(self.d, 'out'))


if __name__ == '__main__':
    unittest.main()
