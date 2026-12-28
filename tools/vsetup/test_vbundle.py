"""VestaHome's set onto the card (vbundle.py): written whole and checked (all its parts or the chosen ones), the stock
shell's starter beside it.

    python -m unittest discover -s VestaHome/tools/vsetup -p "test_*.py"
"""
import os
import shutil
import stat
import sys
import tempfile
import unittest
import zlib
from unittest import mock

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import vbundle   # noqa: E402

INST = b'MZ installer VHINSTVER:1.3.261204.9\0rest'


def put(path, data):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, 'wb') as f:
        f.write(data)


def make_set(base, files, version='261204-00ab', bad=None, more=()):
    """base\\bundle\\VestaBundle with files {where: bytes} (the part 'p') and more parts [(id, {where: bytes})]; bad:
    a where whose line gets a wrong CRC."""
    b = os.path.join(base, 'bundle', 'VestaBundle')
    lines = ['# set', 'version=' + version]
    for part, got in [('p', files)] + list(more):
        lines.append('part=' + part)
        for where, data in got.items():
            crc = zlib.crc32(data) ^ (1 if where == bad else 0)
            lines.append('file=%08x %d %s' % (crc, len(data), where))
            put(os.path.join(b, *where.split('\\')), data)
    lines.append('app=A | \\SDMMC\\OSMapsCE\\A.exe')
    put(os.path.join(b, 'bundle.txt'), ('\r\n'.join(lines) + '\r\n').encode())
    put(os.path.join(b, 'VestaHomeInstall.exe'), INST)
    put(os.path.join(b, 'VestaHomeInstall.sig'), b'sig')
    return b


FILES = {'SDMMC\\OSMapsCE\\A.exe': b'app', 'ResidentFlash\\VHContent\\VHWidgets\\w.ini': b'[w]'}


class Read(unittest.TestCase):
    def setUp(self):
        self.d = tempfile.mkdtemp()

    def tearDown(self):
        shutil.rmtree(self.d)

    def test_the_set_beside_the_app(self):
        b = make_set(self.d, FILES)
        self.assertEqual(vbundle.here(self.d), b)
        self.assertIsNone(vbundle.here(os.path.join(self.d, 'none')))

    def test_its_version_and_files(self):
        text = 'version=261204-00ab\r\npart=p\r\nfile=0000000a 3 SDMMC\\OSMapsCE\\A.exe\r\napp=A | \\x.exe\r\n'
        self.assertEqual(vbundle.read(text), ('261204-00ab', [(10, 3, 'SDMMC\\OSMapsCE\\A.exe')]))
        self.assertEqual(vbundle.read('part=p\n'), (None, []))
        self.assertEqual(vbundle.read('file=0000000a 3 SDMMC\\OSMapsCE\\Voice\\a b c.wav\n')[1],
                         [(10, 3, 'SDMMC\\OSMapsCE\\Voice\\a b c.wav')])

    def test_the_cards_set(self):
        self.assertIsNone(vbundle.on_card(self.d))
        make_set(self.d, FILES)
        put(os.path.join(self.d, 'VestaBundle', 'bundle.txt'), b'version=261201-0001\r\n')
        self.assertEqual(vbundle.on_card(self.d), '261201-0001')


class Write(unittest.TestCase):
    def setUp(self):
        self.d = tempfile.mkdtemp()
        self.card = os.path.join(self.d, 'card')
        os.makedirs(self.card)
        self.said = []

    def tearDown(self):
        shutil.rmtree(self.d)

    def write(self, src):
        return vbundle.write(src, self.card, lambda part, text: self.said.append((part, text)))

    def test_written_whole_with_the_starter(self):
        src = make_set(self.d, FILES)
        self.assertEqual(self.write(src), 'ok')
        b = os.path.join(self.card, 'VestaBundle')
        self.assertEqual(open(os.path.join(b, 'SDMMC', 'OSMapsCE', 'A.exe'), 'rb').read(), b'app')
        self.assertEqual(open(os.path.join(b, 'VestaHomeInstall.sig'), 'rb').read(), b'sig')
        self.assertEqual(open(os.path.join(self.card, 'UPDATE', 'Updater.exe'), 'rb').read(), INST)
        self.assertEqual(vbundle.on_card(self.card), '261204-00ab')
        self.assertFalse(os.path.exists(os.path.join(self.card, 'VestaBundle.new')))
        self.assertEqual(self.said[-1][0], 1.0)
        self.assertEqual(self.said[0], (len(b'app') / vbundle.size(src) * 0.9, 'A.exe'))   # (the set's order)
        self.assertTrue(all(0 <= p <= 1 for p, _ in self.said))

    def test_the_cards_own_files_at_its_root(self):   # (ROMs, the user 2026-12-28: they stayed in VestaBundle)
        rom = 'SDMemory\\ROMs\\NES\\a b.nes'
        src = make_set(self.d, FILES, more=[('retroce', {rom: b'rom', 'ResidentFlash\\VHContent\\R.exe': b'r'})])
        self.write(src)
        there = os.path.join(self.card, 'ROMs', 'NES', 'a b.nes')
        self.assertEqual(open(there, 'rb').read(), b'rom')
        self.assertFalse(os.path.exists(os.path.join(self.card, 'VestaBundle', 'SDMemory')))
        self.assertNotIn('ROMs', open(os.path.join(self.card, 'VestaBundle', 'bundle.txt')).read())
        os.utime(there, (1, 1))
        self.write(src)
        self.assertEqual(os.path.getmtime(there), 1)   # (right already: left alone)
        os.remove(there)
        vbundle.write(src, self.card, lambda p, t: None, keep={'p'})
        self.assertFalse(os.path.exists(there))   # (RetroCE not ticked)
        self.assertEqual(vbundle.size(src) - vbundle.size(src, {'p'}), 4 + len(vbundle.chosen(src, None)) -
                         len(vbundle.chosen(src, {'p'})))

    def test_the_old_set_replaced_its_outcome_gone(self):
        put(os.path.join(self.card, 'VestaBundle', 'result.txt'), b'version=261201-0001\r\n')
        put(os.path.join(self.card, 'VestaBundle', 'SDMMC', 'OSMapsCE', 'old.exe'), b'old')
        self.write(make_set(self.d, FILES))
        self.assertFalse(os.path.exists(os.path.join(self.card, 'VestaBundle', 'result.txt')))
        self.assertFalse(os.path.exists(os.path.join(self.card, 'VestaBundle', 'SDMMC', 'OSMapsCE', 'old.exe')))

    def test_a_file_unlike_its_line_nothing_changed(self):
        put(os.path.join(self.card, 'VestaBundle', 'bundle.txt'), b'version=261201-0001\r\n')
        with self.assertRaises(vbundle.SetError):
            self.write(make_set(self.d, FILES, bad='SDMMC\\OSMapsCE\\A.exe'))
        self.assertEqual(vbundle.on_card(self.card), '261201-0001')
        self.assertFalse(os.path.exists(os.path.join(self.card, 'VestaBundle.new')))
        self.assertFalse(os.path.exists(os.path.join(self.card, 'UPDATE')))

    def test_our_older_starter_replaced(self):
        put(os.path.join(self.card, 'UPDATE', 'Updater.exe'), b'MZ old VHINSTVER:1.0.1\0')
        self.assertEqual(self.write(make_set(self.d, FILES)), 'ok')
        self.assertEqual(open(os.path.join(self.card, 'UPDATE', 'Updater.exe'), 'rb').read(), INST)

    def test_a_foreign_starter_kept(self):
        put(os.path.join(self.card, 'UPDATE', 'Updater.exe'), b'MZ MortScript')
        self.assertEqual(self.write(make_set(self.d, FILES)), 'foreign')
        self.assertEqual(open(os.path.join(self.card, 'UPDATE', 'Updater.exe'), 'rb').read(), b'MZ MortScript')
        self.assertEqual(vbundle.on_card(self.card), '261204-00ab')

    def test_no_room_nothing_written(self):
        src = make_set(self.d, FILES)
        with self.assertRaises(vbundle.SetError):
            vbundle.write(src, self.card, lambda p, t: None, free=lambda path: 10)
        self.assertFalse(os.path.exists(os.path.join(self.card, 'VestaBundle')))
        self.assertFalse(os.path.exists(os.path.join(self.card, 'VestaBundle.new')))

    def test_the_old_sets_room_counts(self):
        src = make_set(self.d, FILES)
        put(os.path.join(self.card, 'VestaBundle', 'big.bin'), b'x' * 100)
        need = vbundle.size(src)   # (room for it only with the old set's gone first)
        self.assertEqual(vbundle.write(src, self.card, lambda p, t: None, free=lambda path: need - 100), 'ok')
        self.assertFalse(os.path.exists(os.path.join(self.card, 'VestaBundle', 'big.bin')))
        other = make_set(os.path.join(self.d, 'o'), {w: d.upper() for w, d in FILES.items()})   # (none kept)
        with self.assertRaises(vbundle.SetError):   # one byte short even so
            vbundle.write(other, self.card, lambda p, t: None, free=lambda path: need - vbundle.size(
                os.path.join(self.card, 'VestaBundle')) - 1)

    def test_just_the_room_for_both_the_old_kept_on_a_failure(self):
        put(os.path.join(self.card, 'VestaBundle', 'bundle.txt'), b'version=261201-0001\r\n')
        src = make_set(self.d, FILES, bad='SDMMC\\OSMapsCE\\A.exe')
        with self.assertRaises(vbundle.SetError):
            vbundle.write(src, self.card, lambda p, t: None, free=lambda path: vbundle.size(src))
        self.assertEqual(vbundle.on_card(self.card), '261201-0001')

    def test_the_installer_unlike_the_apps(self):
        src = make_set(self.d, FILES)
        dst = os.path.join(self.d, 'copy')
        shutil.copytree(src, dst)
        vbundle.check(dst, src)
        put(os.path.join(dst, 'VestaHomeInstall.sig'), b'other')
        with self.assertRaises(vbundle.SetError):
            vbundle.check(dst, src)
        put(os.path.join(dst, 'SDMMC', 'OSMapsCE', 'A.exe'), b'ap')
        with self.assertRaises(vbundle.SetError):   # (the size first)
            vbundle.check(dst, src)

    def test_only_the_chosen_parts(self):
        src = make_set(self.d, FILES, more=[('q', {'SDMMC\\VestaFiles\\F.exe': b'files'})])
        self.assertEqual(vbundle.write(src, self.card, lambda p, t: None, keep={'q'}), 'ok')
        b = os.path.join(self.card, 'VestaBundle')
        self.assertTrue(os.path.isfile(os.path.join(b, 'SDMMC', 'VestaFiles', 'F.exe')))
        self.assertFalse(os.path.exists(os.path.join(b, 'SDMMC', 'OSMapsCE')))
        text = open(os.path.join(b, 'bundle.txt'), encoding='utf-8').read()
        self.assertNotIn('part=p', text)
        self.assertIn('app=A | ', text)   # (the installer adds a shortcut only where its exe is)
        self.assertEqual(vbundle.read(text)[0], '261204-00ab')
        vbundle.check(b, src)

    def test_no_parts_chosen_vestahome_alone(self):
        src = make_set(self.d, FILES)
        self.assertEqual(vbundle.write(src, self.card, lambda p, t: None, keep=set()), 'ok')
        b = os.path.join(self.card, 'VestaBundle')
        self.assertEqual(sorted(os.listdir(b)), ['VestaHomeInstall.exe', 'VestaHomeInstall.sig', 'bundle.txt'])

    def test_the_kept_text(self):
        text = '# s\r\nversion=1\r\npart=a\r\nfile=00000001 1 x\r\npart=b\r\nfile=00000002 2 y\r\napp=A | z\r\n'
        self.assertEqual(vbundle.subset(text, {'b'}), '# s\r\nversion=1\r\npart=b\r\nfile=00000002 2 y\r\napp=A | z\r\n')
        self.assertEqual(vbundle.subset(text, {'a', 'b'}), text)
        self.assertEqual(vbundle.subset(text, set()), '# s\r\nversion=1\r\napp=A | z\r\n')

    def test_the_parts_and_their_sizes(self):
        text = 'version=1\npart=a\nfile=00000001 10 x\nfile=00000001 5 y\npart=b\nfile=00000002 2 z\napp=A | z\n'
        self.assertEqual(vbundle.parts(text), [('a', 15), ('b', 2)])
        self.assertEqual(vbundle.parts('version=1\n'), [])

    def test_the_size_of_the_chosen(self):
        src = make_set(self.d, FILES, more=[('q', {'SDMMC\\VestaFiles\\F.exe': b'files'})])
        full = open(os.path.join(src, 'bundle.txt'), encoding='utf-8', newline='').read()
        self.assertEqual(vbundle.size(src) - vbundle.size(src, {'p'}), 5 + len(full) - len(vbundle.subset(full, {'p'})))

    def test_the_size(self):
        src = make_set(self.d, FILES)
        self.assertEqual(vbundle.size(src), sum(os.path.getsize(os.path.join(r, f))
                                                for r, _, fs in os.walk(src) for f in fs) + len(INST))

    def test_the_themes_of_the_set(self):
        text = ('version=1\npart=themes\nfile=00000001 1 ResidentFlash\\VHContent\\Skin\\Mist\\user_skin.ini\n'
                'file=00000001 1 ResidentFlash\\VHContent\\Skin\\Mist\\a.png\n'
                'file=00000001 1 ResidentFlash\\VHContent\\Skin\\Blue Mist\\user_skin.ini\n'
                'file=00000001 1 ResidentFlash\\VHContent\\Skin\\loose.png\n'
                'part=p\nfile=00000001 1 ResidentFlash\\VHContent\\VHWidgets\\Mist\\x\n')
        self.assertEqual(vbundle.themes(text), ['Blue Mist', 'Mist'])
        self.assertEqual(vbundle.themes('version=1\n'), [])

    def test_the_settings_added(self):
        text = 'version=1\r\npart=a\r\n'
        self.assertEqual(vbundle.with_sets(text, ['screen.skin=Mist', 'screen.accent=476']),
                         'version=1\r\npart=a\r\nset=screen.skin=Mist\r\nset=screen.accent=476\r\n')
        self.assertEqual(vbundle.with_sets(text, []), text)

    def test_the_settings_written(self):
        src = make_set(self.d, FILES, more=[('q', {'SDMMC\\VestaFiles\\F.exe': b'files'})])
        self.assertEqual(vbundle.write(src, self.card, lambda p, t: None, keep={'q'}, sets=['screen.skin=']), 'ok')
        text = open(os.path.join(self.card, 'VestaBundle', 'bundle.txt'), encoding='utf-8').read()
        self.assertTrue(text.endswith('set=screen.skin=\n'))
        self.assertNotIn('part=p', text)
        full = open(os.path.join(src, 'bundle.txt'), encoding='utf-8', newline='').read()
        self.assertEqual(vbundle.size(src, sets=['screen.skin=']) - vbundle.size(src), len('set=screen.skin=\r\n'))
        self.assertEqual(vbundle.chosen(src, None, ['screen.accent=1']), full + 'set=screen.accent=1\r\n')


class Again(unittest.TestCase):
    """Files already right on the card (the old set, a stopped write's VestaBundle.new) kept, not written again; a
    folder held for a while (the antivirus checks the new exes, Explorer open there) waited for."""
    def setUp(self):
        self.d = tempfile.mkdtemp()
        self.card = os.path.join(self.d, 'card')
        os.makedirs(self.card)
        self.new = os.path.join(self.card, 'VestaBundle.new')
        self.was = vbundle.PAUSE
        vbundle.PAUSE = 0

    def tearDown(self):
        vbundle.PAUSE = self.was
        for r, ds, fs in os.walk(self.d):
            for n in ds + fs:
                os.chmod(os.path.join(r, n), stat.S_IWRITE | stat.S_IREAD | stat.S_IEXEC)
        shutil.rmtree(self.d)

    def write(self, src, kept=None, tell=lambda p, t: None, **room):
        return vbundle.write(src, self.card, tell, kept=kept, **room)

    def copied(self, src, kept, **room):
        """The files written from src (the starter too) when the set goes to the card again."""
        got = []
        real = shutil.copyfile
        with mock.patch.object(vbundle.shutil, 'copyfile', side_effect=lambda s, d: got.append(s) or real(s, d)):
            self.assertEqual(self.write(src, kept, **room), 'ok')
        vbundle.check(os.path.join(self.card, 'VestaBundle'), src)
        return [os.path.relpath(s, src) for s in got]

    def test_the_same_set_again_nothing_written(self):
        src = make_set(self.d, FILES)
        self.write(src)
        kept = []
        self.assertEqual(self.copied(src, kept), [])
        self.assertEqual(sorted(kept), sorted(list(FILES) + list(vbundle.ALWAYS)))
        self.assertEqual(open(os.path.join(self.card, 'UPDATE', 'Updater.exe'), 'rb').read(), INST)
        self.assertFalse(os.path.exists(self.new))

    def test_only_the_changed_written(self):
        self.write(make_set(self.d, FILES))
        src = make_set(os.path.join(self.d, 'n'), dict(FILES, **{'SDMMC\\OSMapsCE\\A.exe': b'app2'}))
        kept = []
        self.assertEqual(self.copied(src, kept), [os.path.join('SDMMC', 'OSMapsCE', 'A.exe')])
        self.assertNotIn('SDMMC\\OSMapsCE\\A.exe', kept)
        self.assertIn('ResidentFlash\\VHContent\\VHWidgets\\w.ini', kept)

    def test_a_stopped_write_kept_and_gone_on(self):
        src = make_set(self.d, FILES)

        def stop(part, text):
            raise RuntimeError('stop')   # (the app's Cancelled: any exception but a SetError)
        with self.assertRaises(RuntimeError):
            self.write(src, tell=stop)
        self.assertTrue(os.path.isfile(os.path.join(self.new, 'SDMMC', 'OSMapsCE', 'A.exe')))
        kept = []
        just = vbundle.size(src) - 3   # (just the room for what is not there yet)
        self.assertNotIn(os.path.join('SDMMC', 'OSMapsCE', 'A.exe'), self.copied(src, kept, free=lambda path: just))
        self.assertEqual(kept, ['SDMMC\\OSMapsCE\\A.exe'])

    def test_a_leftover_read_only_cleared(self):
        src = make_set(self.d, FILES)
        for where, data in (('SDMMC\\OSMapsCE\\A.exe', b'bad'), ('stale\\x.bin', b'x'), ('bundle.txt', b'old')):
            p = os.path.join(self.new, *where.split('\\'))
            put(p, data)
            os.chmod(p, stat.S_IREAD)
        self.assertEqual(self.copied(src, []).count(os.path.join('SDMMC', 'OSMapsCE', 'A.exe')), 1)
        self.assertFalse(os.path.exists(os.path.join(self.card, 'VestaBundle', 'stale', 'x.bin')))

    def test_a_read_only_old_set_replaced(self):
        put(os.path.join(self.card, 'VestaBundle', 'r.txt'), b'r')
        os.chmod(os.path.join(self.card, 'VestaBundle', 'r.txt'), stat.S_IREAD)
        self.assertEqual(self.copied(make_set(self.d, FILES), []).count('VestaHomeInstall.exe'), 2)
        self.assertFalse(os.path.exists(os.path.join(self.card, 'VestaBundle', 'r.txt')))

    def test_the_new_set_held_a_while_waited_for(self):
        real, held = os.rename, [2]

        def rename(a, b):
            if a == self.new and held[0]:
                held[0] -= 1
                raise PermissionError(5, 'held')
            return real(a, b)
        with mock.patch.object(vbundle.os, 'rename', side_effect=rename):
            self.assertEqual(self.write(make_set(self.d, FILES)), 'ok')
        self.assertEqual(held, [0])

    def test_held_on_a_stop_kept(self):
        src = make_set(self.d, FILES)
        with mock.patch.object(vbundle.os, 'rename', side_effect=PermissionError(5, 'held')):
            with self.assertRaises(vbundle.SetError) as e:
                self.write(src)
        self.assertEqual((e.exception.kind, e.exception.arg), ('busy', self.new))
        kept = []
        self.assertEqual(self.copied(src, kept), ['VestaHomeInstall.exe'])   # (the starter: not there yet)
        self.assertEqual(len(kept), len(FILES) + 2)

    def test_the_old_sets_files_kept_on_a_bad_new_one(self):
        old = make_set(self.d, FILES)
        self.write(old)
        src = make_set(os.path.join(self.d, 'n'), dict(FILES, **{'SDMMC\\X.exe': b'x'}), bad='SDMMC\\X.exe')
        with self.assertRaises(vbundle.SetError):
            self.write(src)
        vbundle.check(os.path.join(self.card, 'VestaBundle'), old)
        self.assertFalse(os.path.exists(self.new))

    def test_kept_with_no_room_beside_the_old(self):
        self.write(make_set(self.d, FILES))
        src = make_set(os.path.join(self.d, 'n'), dict(FILES, **{'SDMMC\\X.exe': b'xx'}))
        kept = []
        need = 2 + os.path.getsize(os.path.join(src, 'bundle.txt')) + len(INST)   # (X.exe, bundle.txt, the starter)
        need -= os.path.getsize(os.path.join(self.card, 'VestaBundle', 'bundle.txt'))   # (the old set's bytes going)
        with self.assertRaises(vbundle.SetError):   # (a byte short: nothing moved)
            self.write(src, free=lambda path: need - 1)
        self.assertEqual(self.write(src, kept, free=lambda path: need), 'ok')
        vbundle.check(os.path.join(self.card, 'VestaBundle'), src)
        self.assertIn('SDMMC\\OSMapsCE\\A.exe', kept)

    def test_held_for_good(self):
        p = os.path.join(self.d, 'f')
        held = mock.Mock(side_effect=PermissionError(5, 'held'))
        with self.assertRaises(vbundle.SetError) as e:
            vbundle.patient(held, p)
        self.assertEqual((e.exception.kind, e.exception.arg, held.call_count), ('busy', p, vbundle.TRIES))
        with self.assertRaises(FileNotFoundError):   # (not held: no waiting)
            vbundle.patient(mock.Mock(side_effect=FileNotFoundError(2, 'gone')), p)


if __name__ == '__main__':
    unittest.main()
