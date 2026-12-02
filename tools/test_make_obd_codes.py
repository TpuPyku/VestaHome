"""Tests of make_obd_codes.py: the OBD codes' meanings (obd_codes.txt) from the code tables."""
import os
import shutil
import sys
import tempfile
import unittest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import make_obd_codes  # noqa: E402


class TestMake(unittest.TestCase):
    def setUp(self):
        self.dir = tempfile.mkdtemp()

    def tearDown(self):
        shutil.rmtree(self.dir)

    def run_tables(self, *tables):
        src = []
        for i, rows in enumerate(tables):
            p = os.path.join(self.dir, 't%d.csv' % i)
            with open(p, 'w', encoding='cp1251', newline='\r\n') as f:
                f.write('\n'.join(rows) + '\n')
            src.append(p)
        out = os.path.join(self.dir, 'obd_codes.txt')
        make_obd_codes.main(src, out)
        with open(out, encoding='utf-8') as f:
            return [l for l in f.read().splitlines() if not l.startswith('#')]

    def test_unit_list_wins_over_community(self):
        got = self.run_tables(['C0031;Веста (VestaXR);Шасси;01 - чужой текст'],
                              ['C0031;АБС 9.1 (ТИ 12058);Шасси;01 - свой текст'])
        self.assertEqual(got, ['C0031;АБС 9.1 (ТИ 12058);Шасси;01 - свой текст'])

    def test_amt_kept_beside_engine_same_type(self):
        got = self.run_tables(['P0115;Веста (VestaXR);ЭСУД;86 - датчик ОЖ'],
                              ['P0115;AMT (ТИ 12055);Коробка AMT;86 - ОЖ по CAN'])
        self.assertEqual(got, ['P0115;Веста (VestaXR);ЭСУД;86 - датчик ОЖ',
                               'P0115;AMT (ТИ 12055);Коробка AMT;86 - ОЖ по CAN'])

    def test_amt_after_engine_whatever_order(self):
        got = self.run_tables(['P0560;AMT (ТИ 12055);Коробка AMT;17 - выше порога'],
                              ['P0560;ВАЗ (М86);ЭСУД;Напряжение бортсети'])
        self.assertEqual([l.split(';')[1] for l in got], ['ВАЗ (М86)', 'AMT (ТИ 12055)'])

    def test_amt_after_generic_vaz(self):
        got = self.run_tables(['P0115;AMT (ТИ 12055);Коробка AMT;86 - ОЖ по CAN'],
                              ['P0115;ВАЗ (М74 и МЕ17.9.7);ЭСУД;Неверный сигнал датчика ОЖ'])
        self.assertEqual([l.split(';')[1] for l in got], ['ВАЗ (М74 и МЕ17.9.7)', 'AMT (ТИ 12055)'])

    def test_amt_repeat_dropped(self):
        got = self.run_tables(['P0115;AMT (ТИ 12055);Коробка AMT;86 - ОЖ по CAN',
                               'P0115;AMT (ТИ 12055);Коробка AMT;86 - ОЖ по CAN, иначе'])
        self.assertEqual(len(got), 1)


if __name__ == '__main__':
    unittest.main()
