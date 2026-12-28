"""BoomboxCE's phone app onto a phone (phone.py) with a made-up Explorer, and its folder (make_phone.py)."""
import os
import sys
import tempfile
import unittest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import make_phone   # noqa: E402
import phone        # noqa: E402

APK = 'C:\\x\\BoomboxCE-Phone-0.6.4.apk'


class Item:
    """A file (kids None) or a folder of the made-up Explorer; late: a copied file seen at the n-th look only."""
    def __init__(self, name, kids=None, real=False, late=0):
        self.Name, self.kids, self.IsFolder, self.IsFileSystem = name, kids, kids is not None, real
        self.late, self.coming, self.copies = late, None, 0
        self.GetFolder = self

    def Items(self):
        if self.coming:
            self.late -= 1
            if self.late <= 0:
                self.kids.append(Item(self.coming))
                self.coming = None
        return list(self.kids)

    def CopyHere(self, path):
        self.copies += 1
        self.coming = path.rsplit('\\', 1)[-1]


class Shell:
    def __init__(self, *items):
        self.items = items

    def NameSpace(self, n):
        assert n == 17
        return Item('PC', list(self.items))


def redmi(down):
    return Item('Redmi', [Item('Внутренний', [Item('DCIM', []), down])])


class Copy(unittest.TestCase):
    def test_phones_only(self):
        s = Shell(Item('C:', [], real=True), redmi(Item('Download', [])), Item('note.txt'))
        self.assertEqual([n for n, _ in phone.phones(s)], ['Redmi'])

    def test_copied_and_waited_for(self):
        down = Item('Download', [], late=3)
        pumps = []
        self.assertEqual(phone.copy(None, redmi(down), APK, lambda: pumps.append(1), sleep=lambda s: None), 'ok')
        self.assertEqual((down.copies, [k.Name for k in down.kids]), (1, ['BoomboxCE-Phone-0.6.4.apk']))
        self.assertTrue(pumps)

    def test_there_already(self):
        for name in ('BoomboxCE-Phone-0.6.4.apk', 'BoomboxCE-Phone-0.6.4'):   # (the extension hidden)
            down = Item('Загрузки', [Item(name)])
            self.assertEqual(phone.copy(None, redmi(down), APK), 'same')
            self.assertEqual(down.copies, 0)

    def test_locked_or_charging_only(self):
        with self.assertRaisesRegex(phone.PhoneError, 'Передача файлов'):
            phone.copy(None, Item('Redmi', []), APK)

    def test_never_there(self):
        t = [0]
        down = Item('Download', [], late=10 ** 6)
        with self.assertRaisesRegex(phone.PhoneError, 'не появился'):
            phone.copy(None, redmi(down), APK, clock=lambda: t[0], sleep=lambda s: t.__setitem__(0, t[0] + 10))


class Folder(unittest.TestCase):
    def test_the_apk_named_by_its_version(self):
        with tempfile.TemporaryDirectory() as d:
            app = os.path.join(d, 'app')
            rel = os.path.join(app, 'build', 'outputs', 'apk', 'release')
            os.makedirs(rel)
            with open(os.path.join(app, 'build.gradle.kts'), 'w') as f:
                f.write('    versionCode = 10\n    versionName = "0.6.4"\n')
            with open(os.path.join(rel, 'app-release.apk'), 'wb') as f:
                f.write(b'PK')
            self.assertEqual(phone.apk_at(d), '')
            self.assertEqual(make_phone.make(d, app), '0.6.4')
            apk = phone.apk_at(d)
            self.assertEqual((os.path.basename(apk), phone.version_of(apk)), ('BoomboxCE-Phone-0.6.4.apk', '0.6.4'))
            with open(os.path.join(d, phone.FOLDER, 'Как установить.txt'), encoding='utf-8-sig') as f:
                self.assertIn('Разрешить установку из этого источника', f.read())


if __name__ == '__main__':
    unittest.main()
