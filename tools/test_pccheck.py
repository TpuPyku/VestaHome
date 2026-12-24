import unittest

import pccheck


class Parse(unittest.TestCase):
    def test_steps(self):
        self.assertEqual(pccheck.parse('t 618 440; t 1 2 4;d 1 2 3 4 ; w 0.5; s after tap; i sound\\.(a|b); r;'),
                         [('t', [618, 440]), ('t', [1, 2, 4]), ('d', [1, 2, 3, 4]), ('w', [0.5]),
                          ('s', ['after tap']), ('i', ['sound\\.(a|b)']), ('r', [])])

    def test_wrong(self):
        for bad in ('x 1 2', 't 1', 't 1 2 3 4', 's', 'r 1', 't a b'):
            with self.assertRaises(ValueError, msg=bad):
                pccheck.parse(bad)


class Ini(unittest.TestCase):
    def test_lines(self):
        self.assertEqual(pccheck.ini_lines('a.x=1\nsound.loud=1\nsound.eq=2\n', r'^sound\.l'), ['sound.loud=1'])


if __name__ == '__main__':
    unittest.main()
