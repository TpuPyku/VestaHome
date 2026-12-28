"""VestaSetup's steps without the window (vsetup.py): the parts' rows, the cards, the regions' jobs, the end's steps.

    python -m unittest discover -s VestaHome/tools/vsetup -p "test_*.py"
"""
import os
import queue
import sys
import tempfile
import threading
import time
import unittest
from unittest import mock

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import vsetup   # noqa: E402

OVERVIEW = vsetup.maps_app.OVERVIEW


def region(name, files=True):
    return {'name': name, 'title': name.upper(), 'zip': name + '.zip', 'size': 1,
            'full': {'zip': name + '.zip', 'size': 30 * 10 ** 6, 'files': files}}


def catalog(regions, overview=True):
    cat = {'files': 'https://b/maps/', 'mirror': 'http://x/maps/', 'regions': regions}
    if overview:
        cat['overview'] = {'zip': 'overview.zip', 'size': 60 * 10 ** 6, 'files': True, 'date': '2026-12-02'}
    return cat


class Parts(unittest.TestCase):
    def test_titled_with_sizes(self):
        text = 'version=1\npart=osmapsce\nfile=00000001 2500000 x\npart=newone\nfile=00000001 1000 y\n'
        self.assertEqual(vsetup.part_rows(text), [('osmapsce', 'OSMapsCE — карты (программа)', '2.5 МБ'),
                                                  ('newone', 'newone', '1 КБ')])

    def test_the_themes_part_not_shown(self):   # (always written: the look's step chooses one of them)
        text = 'version=1\npart=themes\nfile=00000001 1 x\npart=osmapsce\nfile=00000001 2500000 y\n'
        self.assertEqual([p for p, _, _ in vsetup.part_rows(text)], ['osmapsce'])

    def test_bytes_said(self):
        self.assertEqual(vsetup.human(15 * 10 ** 6), '15.0 МБ')
        self.assertEqual(vsetup.human(2 * 10 ** 9), '2.0 ГБ')
        self.assertEqual(vsetup.human(10 ** 9 - 1), '1000.0 МБ')
        self.assertEqual(vsetup.human(10 ** 5), '0.1 МБ')
        self.assertEqual(vsetup.human(10 ** 5 - 1), '100 КБ')
        self.assertEqual(vsetup.human(1001), '2 КБ')


class Cards(unittest.TestCase):
    def test_a_row_a_card(self):
        rows = vsetup.drive_rows(['E:\\', 'F:\\'], lambda d: 3 * 10 ** 9 if d == 'E:\\' else 5 * 10 ** 6,
                                 lambda d: '261204-33bd' if d == 'F:\\' else None)
        self.assertEqual(rows, ['E:\\   свободно 3.0 ГБ', 'F:\\   свободно 5.0 МБ   (на ней набор 261204-33bd)'])


    def test_no_card_said(self):
        self.assertIn('Обновить список', vsetup.cards_tip([]))
        self.assertEqual(vsetup.cards_tip(['E:\\']), '')


class Regions(unittest.TestCase):
    def test_the_regions_the_overview_once(self):
        cat = catalog([region('a'), region('b')])
        jobs, missing = vsetup.region_jobs(cat, ['a', 'b'], None, None)
        self.assertEqual([n for n, _ in jobs], ['a', 'b', OVERVIEW])
        self.assertEqual(missing, [])

    def test_nowhere_said(self):
        cat = catalog([region('a'), region('b', files=False)])
        jobs, missing = vsetup.region_jobs(cat, ['b', 'a'], None, None)
        self.assertEqual(([n for n, _ in jobs], missing), (['a', OVERVIEW], ['b']))
        self.assertEqual(vsetup.region_jobs(catalog([region('b', files=False)]), ['b'], None, None), ([], ['b']))

    def test_the_overview_not_again(self):
        cat = catalog([region('a')])
        jobs, _ = vsetup.region_jobs(cat, ['a'], '20261202', '2026-12-02')
        self.assertEqual([n for n, _ in jobs], ['a'])
        self.assertEqual(vsetup.region_jobs(cat, [], None, None), ([], []))

    def test_a_fresh_region_not_again(self):   # (the user 2026-12-25: the same build was downloaded and written again)
        cat = catalog([region('a'), region('b'), region('c', files=False)])
        jobs, missing = vsetup.region_jobs(cat, ['a', 'b', 'c'], '20261202', '2026-12-02', ['a', 'c'])
        self.assertEqual(([n for n, _ in jobs], missing), (['b'], []))
        self.assertEqual(vsetup.region_jobs(cat, ['a'], '20261202', '2026-12-02', ['a']), ([], []))

    def test_the_overview_beside_a_fresh_region(self):
        jobs, _ = vsetup.region_jobs(catalog([region('a')]), ['a'], None, None, ['a'])
        self.assertEqual([n for n, _ in jobs], [OVERVIEW])

    def test_the_fresh_ones_of_the_chosen(self):
        states = {'a': 'ok', 'b': 'update', 'c': 'new', 'd': 'ok'}
        self.assertEqual(vsetup.fresh_names(states, {'a', 'b', 'c'}), ['a'])

    def test_what_is_chosen_said(self):
        self.assertEqual(vsetup.chosen_text(2, 0, 30 * 10 ** 6), 'Выбрано областей: 2, скачать 30.0 МБ')
        self.assertEqual(vsetup.chosen_text(3, 1, 30 * 10 ** 6),
                         'Выбрано областей: 3, скачать 30.0 МБ. Уже на карте и не изменились: 1 — заново не пишутся')

    def test_the_overview_not_in_the_store(self):
        cat = catalog([region('a')])
        cat['overview'] = {'zip': 'overview.zip', 'size': 5, 'date': 'd', 'disk': {'size': 7}}   # (an old Disk's)
        jobs, _ = vsetup.region_jobs(cat, ['a'], None, None)
        self.assertEqual([n for n, _ in jobs], ['a'])

    def test_their_bytes(self):
        cat = catalog([region('a'), region('b', files=False)])
        jobs, _ = vsetup.region_jobs(cat, ['a', 'b'], None, None)
        self.assertEqual(vsetup.jobs_bytes(jobs), (30 + 60) * 10 ** 6)

    def test_a_rows_text_and_the_chosen_rows(self):
        cat = catalog([region('a'), region('b', files=False)])
        self.assertEqual(vsetup.region_row(cat, cat['regions'][0]), 'A — 30.0 МБ')
        self.assertEqual(vsetup.region_row(cat, cat['regions'][1]), 'B — нет архива')
        self.assertEqual(vsetup.region_row(cat, cat['regions'][0], 'ok'), 'A — уже на карте')
        self.assertEqual(vsetup.region_row(cat, cat['regions'][0], 'update'), 'A — обновление, 30.0 МБ')
        self.assertEqual(vsetup.region_row(cat, cat['regions'][1], 'update'), 'B — нет архива')
        self.assertEqual(vsetup.picked_rows(cat['regions'], {'b', 'x'}), [1])

    def test_the_maps_states_on_the_card(self):   # (the map's colours: fresh on the card, an update, none)
        a, b, c = region('a'), region('b'), region('c')
        a['date'], b['date'], c['date'] = '2026-12-07', '2026-12-07', '2026-12-07'
        cat = catalog([a, b, c])
        with tempfile.TemporaryDirectory() as card:
            for name, day in (('a', '2026-12-07'), ('b', '2026-11-30')):
                os.makedirs(os.path.join(card, 'OSMapsData', name))
                with open(os.path.join(card, 'OSMapsData', name, 'region.txt'), 'w', encoding='utf-8') as f:
                    f.write('name=%s\ndate=%s\n' % (name, day))
            self.assertEqual(vsetup.map_states(cat, card), {'a': 'ok', 'b': 'update', 'c': 'new'})
        self.assertEqual(vsetup.map_states(cat, None), {'a': 'new', 'b': 'new', 'c': 'new'})   # (no card yet)

    def test_the_map_title(self):
        cat = catalog([region('a')])
        self.assertEqual(vsetup.map_title(cat, 'a'), 'A')
        self.assertEqual(vsetup.map_title(cat, 'x'), 'x')   # (an outline the catalog has not: its name)

    def test_the_list_by_title_far_last(self):
        a, b, c = region('a'), region('b'), region('c')
        a['title'], b['title'], c['title'] = 'Яр', 'Ар', 'Бр'
        c['far'] = True
        self.assertEqual([r['name'] for r in vsetup.region_list(catalog([a, b, c]), '')], ['b', 'a', 'c'])
        self.assertEqual([r['name'] for r in vsetup.region_list(catalog([a, b, c]), 'я')], ['a'])


class Look(unittest.TestCase):   # the theme and the accent (the user 2026-12-05)
    def test_the_settings_of_the_choice(self):
        self.assertEqual(vsetup.sets_of(vsetup.KEEP, vsetup.KEEP_ACCENT), [])
        self.assertEqual(vsetup.sets_of('', vsetup.KEEP_ACCENT), ['screen.skin='])
        self.assertEqual(vsetup.sets_of('Blue Mist', 0), ['screen.skin=Blue Mist', 'screen.accent=0'])
        self.assertEqual(vsetup.sets_of('Blue Mist', 476), ['screen.skin=Blue Mist', 'screen.accent=476'])
        self.assertEqual(vsetup.sets_of(vsetup.KEEP, 130), ['screen.accent=130'])

    def test_the_themes_offered(self):
        self.assertEqual(vsetup.theme_rows(['Blue Mist']),
                         [(vsetup.KEEP, 'Не менять'), ('', 'Стандартная'), ('Blue Mist', 'Blue Mist')])

    def test_the_accents_offered(self):
        rows = vsetup.accent_rows()
        self.assertEqual(rows[0], (vsetup.KEEP_ACCENT, 'Не менять', None))
        self.assertEqual(rows[1], (130, 'Марс', '#ff6b1a'))
        self.assertEqual([r[0] for r in rows[2:]], [195, 247, 372, 476, 619, 691, 0])
        self.assertEqual(rows[-1], (0, 'Как в теме', None))
        self.assertEqual(rows[5], (476, 'Дайвинг', '#4f7aca'))

    def test_the_look_said(self):
        self.assertEqual(vsetup.look_tip(vsetup.KEEP, vsetup.KEEP_ACCENT), 'Тема и акцент на ГУ останутся как есть.')
        self.assertEqual(vsetup.look_tip('Blue Mist', vsetup.KEEP_ACCENT),
                         'После установки: тема «Blue Mist» — с первого запуска VestaHome.')
        self.assertEqual(vsetup.look_tip('', 476), 'После установки: тема «Стандартная» — с первого запуска '
                         'VestaHome, акцент «Дайвинг».')
        self.assertEqual(vsetup.look_tip(vsetup.KEEP, 130), 'После установки: акцент «Марс».')
        self.assertEqual(vsetup.look_tip(vsetup.KEEP, 0), 'После установки: акцент «Как в теме».')


class Steps(unittest.TestCase):
    def test_the_regions_with_osmapsce_the_phone_with_boomboxce(self):
        self.assertEqual([vsetup.next_step(s, True, True) for s in range(7)], [1, 2, 3, 4, 5, 6, 7])
        self.assertEqual((vsetup.next_step(3, False, True), vsetup.next_step(5, True, False)), (5, 7))
        self.assertEqual([vsetup.prev_step(s, True, True) for s in (1, 2, 3, 4, 5)], [0, 1, 2, 3, 4])
        self.assertEqual(vsetup.prev_step(5, False, False), 3)
        self.assertEqual(vsetup.STEPS[vsetup.PHONE], 'Телефон')
        self.assertEqual(vsetup.STEPS[vsetup.LOOK], 'Оформление')
        self.assertEqual(vsetup.STEPS[vsetup.REGIONS], 'Карты областей')
        self.assertEqual((vsetup.STEPS[vsetup.WRITE], vsetup.STEPS[vsetup.DONE]), ('Запись', 'Готово'))

    def test_the_buttons(self):
        self.assertEqual(vsetup.buttons(0, True, True), (False, True, 'Далее >'))
        self.assertEqual(vsetup.buttons(1, True, True), (True, True, 'Далее >'))
        self.assertEqual(vsetup.buttons(2, True, True), (True, True, 'Далее >'))
        self.assertEqual(vsetup.buttons(2, False, True), (True, True, 'Далее >'))
        self.assertEqual(vsetup.buttons(3, True, True), (True, True, 'Далее >'))
        self.assertEqual(vsetup.buttons(3, False, True), (True, True, 'Записать'))
        self.assertEqual(vsetup.buttons(4, True, True), (True, True, 'Записать'))
        self.assertEqual(vsetup.buttons(5, True, True)[:2], (False, False))
        self.assertEqual(vsetup.buttons(6, True, True), (False, True, 'Далее >'))
        self.assertEqual(vsetup.buttons(7, True, True)[:2], (False, False))

    def test_a_buttons_state(self):
        self.assertEqual(vsetup.on_off(True), ['!disabled'])
        self.assertEqual(vsetup.on_off(False), ['disabled'])

    def test_the_windows_icon(self):
        with tempfile.TemporaryDirectory() as d:
            self.assertEqual(vsetup.icon_path(d), '')
            open(os.path.join(d, 'app.ico'), 'wb').close()
            self.assertEqual(vsetup.icon_path(d), os.path.join(d, 'app.ico'))

    def test_the_end_tip(self):
        self.assertEqual(vsetup.done_tip([]), '')
        self.assertEqual(vsetup.done_tip(['a', 'b']), 'Нет готовых архивов для: a, b')

    def test_the_errors_said(self):
        self.assertIn('A.exe', vsetup.error_text(vsetup.vbundle.SetError('crc', 'SDMMC\\A.exe')))
        self.assertIn('1500 МБ', vsetup.error_text(vsetup.vbundle.SetError('room', 1500.2)))
        self.assertEqual(vsetup.error_text(vsetup.maps_app.Cancelled()), 'Остановлено.')
        self.assertEqual(vsetup.error_text(OSError('нет сети')), 'Ошибка: нет сети')
        held = vsetup.error_text(vsetup.vbundle.SetError('busy', 'I:\\VestaBundle.new'))
        self.assertIn('I:\\VestaBundle.new', held)
        self.assertIn('антивирус', held)

    def test_the_kept_said(self):
        self.assertEqual(vsetup.kept_text(0), '')
        self.assertEqual(vsetup.kept_text(12), 'Не изменились и не записаны заново файлов: 12.')

    def test_the_room(self):
        self.assertIsNone(vsetup.space_problem(10, 10))
        self.assertEqual(vsetup.space_problem(3 * 10 ** 9, 10 ** 9), 'Не хватает места: нужно 3.0 ГБ, свободно 1.0 ГБ')


class Writing(unittest.TestCase):   # the maps' part of the writing: the jobs, the cameras into the fresh ones
    def written(self, jobs, fresh, cams):
        with mock.patch.object(vsetup.vbundle, 'write', return_value='ok'), \
                mock.patch.object(vsetup.Maps, 'fetch_ready') as fetch, \
                mock.patch.object(vsetup.Maps, 'add_cams', return_value='') as add:
            news = queue.Queue()
            vsetup.write_all('src', 'X:', None, None, catalog([]), jobs, cams, news, threading.Event(), fresh)
        return fetch.call_args_list, add.call_args_list, list(news.queue)[-1]

    def test_all_fresh_nothing_downloaded(self):
        self.assertEqual(self.written([], ['a'], False), ([], [], ('done', 'ok')))

    def test_the_cameras_into_the_fresh_ones(self):
        jobs = [('b', region('b'))]
        self.assertEqual(self.written(jobs, ['a'], True),
                         ([mock.call(jobs, 'X:', True)], [mock.call('X:', ['a'])], ('done', 'ok')))


class End(unittest.TestCase):
    def test_the_stock_shells_way(self):
        steps = vsetup.hu_steps('ok', False)
        self.assertIn('«Навигация»', steps[1])
        self.assertIn('Дождитесь окна «Готово»', steps[1])   # (VL17 2026-12-25: restarted before the job was armed)
        self.assertIn('крутилку громкости на 10 секунд', steps[2])
        self.assertIn('Набор программ', steps[4])
        self.assertIn('всё, что на ГУ новее, останется', steps[4])   # (the navigator added later, 2026-12-08)
        self.assertFalse(any('OSMapsData' in s for s in steps))

    def test_a_foreign_starter(self):
        steps = vsetup.hu_steps('foreign', False)
        self.assertTrue(any('Updater.exe' in s for s in steps))
        self.assertFalse(any('«Навигация» и ответьте' in s for s in steps))

    def test_maps_said(self):
        self.assertTrue(any('OSMapsData' in s for s in vsetup.hu_steps('ok', True)))


class Window(unittest.TestCase):   # the regions' step in its window (tkinter, off the screen)
    def wizard(self, tmp, outlines):
        import tkinter
        import tkinter.ttk
        src = os.path.join(tmp, 'set')
        os.makedirs(src)
        with open(os.path.join(src, 'bundle.txt'), 'w', encoding='utf-8') as f:
            f.write('part=osmapsce\n')
        w = vsetup.Wizard(tkinter, tkinter.ttk, src)
        w.root.geometry('+-3000+-3000')
        w.drive = os.path.join(tmp, 'card')
        os.makedirs(os.path.join(w.drive, 'OSMapsData', 'b_oblast'))
        with open(os.path.join(w.drive, 'OSMapsData', 'b_oblast', 'region.txt'), 'w', encoding='utf-8') as f:
            f.write('name=b_oblast\ndate=d2\n')
        a, b = region('a_oblast'), region('b_oblast')
        a['date'] = b['date'] = 'd2'
        cat = catalog([a, b])
        with mock.patch.object(vsetup.maps_app, 'load_catalog', lambda: cat), \
                mock.patch.object(vsetup.maps_app, 'load_outlines', outlines):
            w.show(vsetup.REGIONS)
            for _ in range(250):   # (the catalog and the outlines in a thread)
                w.root.update()
                if w.cat and w.shapes is not None:
                    break
                time.sleep(0.02)
            w.root.update()
        return w

    def test_the_regions_map(self):
        """The map beside the list (the user 2026-12-07): a click on a region picks it in the list too, again lets it
        go; a region fresh on the card lit green; the title under the mouse; the map again on coming back."""
        shapes = {'a_oblast': [[[40, 50], [44, 50], [44, 54], [40, 54], [40, 50]]],
                  'b_oblast': [[[50, 50], [54, 50], [54, 54], [50, 54], [50, 50]]]}
        with tempfile.TemporaryDirectory() as tmp:
            w = self.wizard(tmp, lambda: shapes)
            try:
                c = w.regmap.canvas
                item = c.find_withtag('r:a_oblast')[0]
                x0, y0, x1, y1 = c.bbox(item)
                ev = type('E', (), {'x': (x0 + x1) // 2, 'y': (y0 + y1) // 2})()
                w.regmap.press_at(ev)
                w.regmap.release(ev)
                self.assertEqual(w.chosen, {'a_oblast'})
                self.assertEqual([w.shown[i]['name'] for i in w.list.curselection()], ['a_oblast'])   # the list too
                self.assertEqual(c.itemcget(item, 'fill'), vsetup.maps_app.ACCENT)
                self.assertEqual(c.itemcget(c.find_withtag('r:b_oblast')[0], 'fill'), vsetup.maps_app.FRESH)
                w.regmap.motion(ev)
                self.assertEqual(c.itemcget(w.regmap.hover, 'text'), 'A_OBLAST')
                self.assertIn('Выбрано областей: 1', w.tip.cget('text'))
                w.regmap.press_at(ev)
                w.regmap.release(ev)
                self.assertEqual((w.chosen, w.list.curselection()), (set(), ()))   # again: let go
                w.map_pick('x_oblast')
                self.assertEqual(w.chosen, set())   # (an outline not in the catalog: nothing)
                w.show(vsetup.LOOK)
                w.show(vsetup.REGIONS)
                w.root.update()
                self.assertEqual(len(w.regmap.canvas.find_withtag('region')), 2)   # back: drawn from the kept ones
            finally:
                w.root.destroy()

    def test_no_outlines_the_list_alone(self):
        def no_map():
            raise OSError('not reached')
        with tempfile.TemporaryDirectory() as tmp:
            w = self.wizard(tmp, no_map)
            try:
                self.assertEqual(w.shapes, {})
                self.assertEqual(w.regmap.canvas.find_withtag('region'), ())
                self.assertEqual(w.list.size(), 2)
            finally:
                w.root.destroy()


    def test_stopped_gone_on(self):
        """After a stop (an error) on the writing step: «Продолжить» writes on (the user 2026-12-07), «Назад» too;
        the files kept are said at the end."""
        import tkinter
        import tkinter.ttk
        with tempfile.TemporaryDirectory() as tmp, mock.patch.object(vsetup, 'write_all') as run:
            src = os.path.join(tmp, 'set')
            os.makedirs(src)
            with open(os.path.join(src, 'bundle.txt'), 'w', encoding='utf-8') as f:
                f.write('part=p\n')
            w = vsetup.Wizard(tkinter, tkinter.ttk, src)
            try:
                w.root.geometry('+-3000+-3000')
                w.drive = tmp
                w.show(vsetup.WRITE)
                w.on_error('Остановлено.')
                self.assertEqual(w.stop_button.cget('text'), 'Продолжить')
                self.assertIn('Продолжить', w.tip.cget('text'))
                self.assertFalse(w.back.instate(['disabled']))
                w.stop_button.invoke()
                w.root.update()
                self.assertEqual(run.call_count, 2)
                self.assertEqual((w.stop_button.cget('text'), w.same), ('Остановить', 0))
                self.assertTrue(w.back.instate(['disabled']))
                w.on_kept(3)
                w.on_done('ok')
                self.assertIn('файлов: 3', w.tip.cget('text'))
            finally:
                w.root.destroy()


if __name__ == '__main__':
    unittest.main()
