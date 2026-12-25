import unittest

import bootloader


class Newest(unittest.TestCase):
    def test_the_latest_as_waf_names_it(self):
        vs = [{'installationVersion': v} for v in ('15.9.28307.1', '16.11.38010.14', '16.2.1.0')]
        self.assertEqual(bootloader.newest(vs), 'msvc 16.11')

    def test_none(self):
        with self.assertRaises(SystemExit):
            bootloader.newest([])


if __name__ == '__main__':
    unittest.main()
