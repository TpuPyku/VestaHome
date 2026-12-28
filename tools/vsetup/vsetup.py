"""VestaSetup - VestaHome and its programs onto a memory card, step by step (the user 2026-12-04: a program of its own,
not the maps loader's): 1) the card, 2) the parts (VestaHome always, the rest ticked; its themes always), 3) the look
- VestaHome's theme and accent (the user 2026-12-05), 4) the maps of the regions (OSMapsCE ticked: the ready archives,
the maps loader's code - OSMapsCE/offline/maps_app.py), 5) the writing, each file checked (vbundle.py), 6) the phone:
BoomboxCE's app copied onto it (phone.py; BoomboxCE ticked, the user 2026-12-28), 7) what to do on the head unit. The set itself: bundle\\VestaBundle\\ beside it (build.bat:
make_bundle_payload.py, then PyInstaller).

    python vsetup.py
"""
import os
import queue
import shutil
import sys
import threading
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..', '..', '..', 'OSMapsCE', 'offline'))   # (the exe: inside it)
os.environ['OSMAPS_LANG'] = 'ru'   # the loader's texts in Russian, as this program's
import maps_app   # noqa: E402
import phone      # noqa: E402
import vbundle    # noqa: E402

APP = 'VestaHome-Setup'
RELEASE = '2.0'
TITLES = {'widgets': 'Примеры виджетов', 'radiologos': 'Логотипы радиостанций',
          'vestaauto': 'Android Auto (VestaAuto)', 'vestatrip': 'Бортовой компьютер (VestaTrip)',
          'osmapsce': 'OSMapsCE — карты (программа)', 'vestafiles': 'Файлы и Блокнот (VestaFiles)',
          'citychase': 'Игра CityChase (погоня, только на стоянке)',
          'doomce': 'Игра DOOM (DoomCE, Freedoom; только на стоянке)',
          'retroce': 'Ретро-игры Денди и Sega (RetroCE, для пассажиров)',
          'boomboxce': 'Музыка BoomboxCE (файлы, Яндекс Музыка)', 'yamapsce': 'Яндекс карты (YaMapsCE)'}
STEPS = ('Начало', 'Карта памяти', 'Что установить', 'Оформление', 'Карты областей', 'Запись', 'Телефон', 'Готово')
LOOK, REGIONS, WRITE, PHONE, DONE = 3, 4, 5, 6, 7
MAP_W, MAP_H = 470, 330   # the regions' map beside their list
HIDDEN = {'themes'}   # parts not offered: always written (the look's step picks one of the themes)
KEEP = '*'            # the theme as it is on the unit (no folder is named so)
# VestaHome's accents (VestaCore vtheme kVAccents): paint code, name, colour; the theme's own colour after them - 0
# (the user 2026-12-05: Марс always the orange)
KEEP_ACCENT = -1      # the accent as it is on the unit
ACCENTS = ((130, 'Марс', '#ff6b1a'), (195, 'Сердолик', '#dc3c3c'), (247, 'Карфаген', '#c3b89c'),
           (372, 'Криптон', '#72c059'), (476, 'Дайвинг', '#4f7aca'), (619, 'Булат', '#abbad8'),
           (691, 'Платина', '#eeeeee'))


def human(n):
    return '%.1f ГБ' % (n / 1e9) if n >= 1e9 else '%.1f МБ' % (n / 1e6) if n >= 1e5 else '%d КБ' % -(-n // 1000)


def part_rows(text):
    """[(part id, its title, its size)] of the set's bundle.txt."""
    return [(p, TITLES.get(p, p), human(n)) for p, n in vbundle.parts(text) if p not in HIDDEN]


def theme_rows(themes):
    """[(value, title)] of the look's themes: as it is, the standard, the set's."""
    return [(KEEP, 'Не менять'), ('', 'Стандартная')] + [(t, t) for t in themes]


def accent_rows():
    """[(paint code, title, colour)]: as it is, the paints, the theme's own (0)."""
    return [(KEEP_ACCENT, 'Не менять', None)] + list(ACCENTS) + [(0, 'Как в теме', None)]


def sets_of(theme, accent):
    """The set= lines of the choice (VestaHome.ini's screen.skin, screen.accent)."""
    return (['screen.skin=' + theme] if theme != KEEP else []) + (['screen.accent=%d' % accent] if accent != KEEP_ACCENT else [])


def look_tip(theme, accent):
    said = (['тема «%s» — с первого запуска VestaHome' % (theme or 'Стандартная')] if theme != KEEP else []) + \
        (['акцент «%s»' % next(n for c, n, _ in accent_rows() if c == accent)] if accent != KEEP_ACCENT else [])
    return 'После установки: %s.' % ', '.join(said) if said else 'Тема и акцент на ГУ останутся как есть.'


def drive_rows(drives, free, on_card):
    rows = []
    for d in drives:
        v = on_card(d)
        rows.append('%s   свободно %s' % (d, human(free(d))) + ('   (на ней набор %s)' % v if v else ''))
    return rows


def cards_tip(rows):
    return '' if rows else 'Съёмных дисков нет: вставьте карту и нажмите «Обновить список» (или «Другая папка…»).'


def whole_size(entry):
    return entry.get('full', entry)['size']


def region_jobs(cat, names, have_tiles, have_trunk, fresh=()):
    """([(folder, entry)], the names with no ready archive): the chosen regions' ready archives (the bucket's, the
    mirror after: maps_app.whole_urls; Yandex Disk's gone - the user 2026-12-18), the overview's pack once when the
    card needs it (maps_app.pack_needed). fresh: the chosen ones not to write again (fresh_names)."""
    chosen = [r for r in cat['regions'] if r['name'] in names and r['name'] not in fresh]
    jobs = [(r['name'], r) for r in chosen if maps_app.whole_ok(cat, r)]
    missing = [r['name'] for r in chosen if not maps_app.whole_ok(cat, r)]
    if (jobs or fresh) and overview_needed(cat, have_tiles, have_trunk):
        jobs.append((maps_app.OVERVIEW, cat['overview']))
    return jobs, missing


def overview_needed(cat, have_tiles, have_trunk):
    """The overview's pack wanted on the card (maps_app.pack_needed) and ready in the store."""
    ov = cat.get('overview')
    return bool(ov and maps_app.pack_needed(ov, have_tiles, have_trunk) and maps_app.whole_ok(cat, ov))


def fresh_names(states, names):
    """The chosen regions the card has in the catalog's build: not downloaded again (the user 2026-12-25)."""
    return sorted(n for n in names if states.get(n) == 'ok')


def chosen_text(n, fresh, size):
    text = 'Выбрано областей: %d, скачать %s' % (n, human(size))
    return text + ('. Уже на карте и не изменились: %d — заново не пишутся' % fresh if fresh else '')


def region_row(cat, r, state='new'):
    if state == 'ok':
        what = 'уже на карте'
    elif not maps_app.whole_ok(cat, r):
        what = 'нет архива'
    else:
        what = ('обновление, ' if state == 'update' else '') + human(whole_size(r))
    return '%s — %s' % (maps_app.row_title(r), what)


def picked_rows(shown, chosen):
    return [i for i, r in enumerate(shown) if r['name'] in chosen]


def map_states(cat, drive):
    """The regions on the card against the catalog (the map's colours, maps_app.region_look); no card: all new."""
    return maps_app.states(cat, maps_app.installed(drive) if drive else {})


def map_title(cat, name):   # the region under the mouse on the map
    return next((maps_app.row_title(r) for r in cat['regions'] if r['name'] == name), name)


def buttons(step, osm, app):
    """(back on, next on, next's text) at the step."""
    return (0 < step < WRITE, step < WRITE or step == PHONE,
            'Записать' if next_step(step, osm, app) == WRITE else 'Далее >')


def on_off(on):
    return ['!disabled' if on else 'disabled']


def done_tip(missing):
    return 'Нет готовых архивов для: %s' % ', '.join(missing) if missing else ''


def kept_text(n):
    """The set's files already right on the card (the user 2026-12-07: not written again)."""
    return 'Не изменились и не записаны заново файлов: %d.' % n if n else ''


def jobs_bytes(jobs):
    return sum(whole_size(e) for _, e in jobs)


def region_list(cat, text):
    return maps_app.matching(cat, text)


def next_step(step, osm, app, way=1):
    """The step after (way -1: before): the regions with OSMapsCE only, the phone with BoomboxCE and its APK only."""
    step += way
    return step + way if step == REGIONS and not osm or step == PHONE and not app else step


def prev_step(step, osm, app):
    return next_step(step, osm, app, -1)


def phones_tip(names):
    return ('Выберите телефон и нажмите «Скопировать на телефон».' if names else
            'Телефона не видно. Разблокируйте его и в шторке выберите «Передача файлов», затем «Найти телефон».')


def copied_text(got, name):
    return ('Скопировано: «Загрузки» (Download) на %s. Теперь установите — пункт 2.' if got == 'ok' else
            'Этот файл на %s уже есть, в «Загрузках» (Download). Установите его — пункт 2.') % name


def phone_job(do, news, kind):
    """do() of phone.py (its thread): (kind, what it gave) or ('phone_tip', the trouble)."""
    try:
        news.put((kind, do()))
    except Exception as e:   # (PhoneError; Explorer's own errors: the way by hand is on the page)
        text = str(e) if isinstance(e, phone.PhoneError) else 'Не получилось: %s. Скопируйте файл сами.' % (e,)
        news.put(('phone_tip', text))


def error_text(e):
    if isinstance(e, maps_app.Cancelled):
        return 'Остановлено.'
    if isinstance(e, vbundle.SetError) and e.kind == 'room':
        return 'На карте мало места: нужно %.0f МБ. Набор не записан.' % e.arg
    if isinstance(e, vbundle.SetError) and e.kind == 'busy':
        return ('%s занят другой программой (открыт в проводнике или проверяется антивирусом). Закройте его или '
                'подождите минуту.' % e.arg)
    if isinstance(e, vbundle.SetError):
        return 'Файл %s после записи не совпал с исходным: карта неисправна или вынута. Набор не записан.' % e.arg
    return 'Ошибка: %s' % e


def space_problem(need, free):
    return None if need <= free else 'Не хватает места: нужно %s, свободно %s' % (human(need), human(free))


def hu_steps(starter, maps):
    """What to do on the head unit after the writing ('ok': the card's UPDATE\\Updater.exe is the installer; 'foreign':
    another program's, kept)."""
    steps = ['Безопасно извлеките карту из ПК и вставьте её в слот SD-карты ГУ.']
    if starter == 'ok':
        steps.append('ГУ со штатной оболочкой: нажмите «Навигация» и ответьте «Да» на вопрос «Установить VestaHome '
                     'и набор программ с карты?». Дождитесь окна «Готово»: если перезагрузить ГУ раньше, ничего не '
                     'установится.')
    else:
        steps.append('На карте уже был чужой UPDATE\\Updater.exe — он оставлен, и «Навигация» запустит его. Удалите '
                     'его с карты и запишите набор снова.')
    steps += ['Перезагрузите ГУ: зажмите крутилку громкости на 10 секунд. При загрузке на чёрном экране «VestaHome: '
              'установка с карты» идёт установка — не вынимайте карту.',
              'Затем сам откроется VestaHome с итогом установки; ярлыки программ — в «Программах».',
              'Если VestaHome уже стоит (так же — чтобы позже добавить или обновить любую программу или дополнение из '
              'списка: OSMapsCE, VestaTrip, VestaAuto…): экран обновления откроется сам, когда VestaHome увидит карту; '
              'строка «Набор программ … — можно установить» (или «…его программы; всё, что на ГУ новее, останется») → кнопка '
              '«Обновить», затем перезагрузите ГУ (зажмите крутилку громкости на 10 секунд).']
    if maps:
        steps.append('Карты областей — в папке OSMapsData в корне карты: OSMapsCE найдёт их сам, карту не вынимайте.')
    return steps


class Maps:
    """The maps loader's ready-archive download (maps_app.App.fetch_ready) without its window: its queue, its stop."""
    tell = maps_app.App.tell
    add_cams = maps_app.App.add_cams
    fetch_ready = maps_app.App.fetch_ready

    def __init__(self, cat, news, stop):
        self.cat, self.news, self.stop = cat, news, stop


def write_all(src, drive, keep, sets, cat, jobs, cams, news, stop, fresh=()):
    """The writing (its thread): the set, then the regions' archives (cams: the cameras into the fresh ones too);
    ('done', starter) or ('error', text) last."""
    head = lambda h: lambda part, text: Maps.tell(m, h, part, text)   # noqa: E731
    m = Maps(cat, news, stop)
    try:
        same = []
        starter = vbundle.write(src, drive, head('Набор VestaHome'), keep=keep, sets=sets, kept=same)
        news.put(('kept', len(same)))
        if jobs:
            m.fetch_ready(jobs, drive, cams)
        if cams and fresh:
            m.add_cams(drive, fresh)
        news.put(('done', starter))
    except Exception as e:   # (shown on the writing step: the user goes back and tries again)
        news.put(('error', error_text(e)))


class Wizard:
    def __init__(self, tk, ttk, src):
        self.tk, self.ttk, self.src = tk, ttk, src
        self.root = tk.Tk()
        self.root.title('%s %s.%s' % (APP, RELEASE, time.strftime('%y%m%d')))
        self.root.geometry('860x560')   # (the regions' map, 2026-12-07: was 760 x 540)
        self.root.iconbitmap(default=icon_path(bundle_base()))   # (not Tk's feather; '' - none built yet)
        self.text = vbundle.text_of(src)
        self.keep = {p: tk.BooleanVar(value=True) for p, _ in vbundle.parts(self.text)}
        self.cams = tk.BooleanVar(value=True)
        self.theme, self.accent = tk.StringVar(value=KEEP), tk.IntVar(value=KEEP_ACCENT)
        self.drive, self.cat, self.chosen, self.step = None, None, set(), 0
        self.apk = phone.apk_at(program_dir())
        self.shapes = None   # the regions' outlines (maps_app.load_outlines; {} - none to be had)
        self.news, self.stop = queue.Queue(), threading.Event()
        self.head = ttk.Label(self.root, font=('Segoe UI', 14, 'bold'))
        self.head.pack(anchor='w', padx=16, pady=(12, 4))
        self.body = ttk.Frame(self.root)
        self.body.pack(fill='both', expand=True, padx=16)
        bar = ttk.Frame(self.root)
        bar.pack(fill='x', padx=16, pady=12)
        self.back = ttk.Button(bar, text='< Назад', command=self.go_back)
        self.next = ttk.Button(bar, text='Далее >', command=self.go_next)
        ttk.Button(bar, text='Выход', command=self.root.destroy).pack(side='right')
        self.next.pack(side='right', padx=6)
        self.back.pack(side='right')
        self.show(0)
        self.root.after(100, self.poll)

    def osm(self):
        return self.keep.get('osmapsce', self.tk.BooleanVar(value=False)).get()

    def app(self):   # BoomboxCE ticked, its phone app beside this program
        return bool(self.apk) and self.keep.get('boomboxce', self.tk.BooleanVar(value=False)).get()

    def show(self, step):
        self.step = step
        for w in self.body.winfo_children():
            w.destroy()
        self.head.configure(text='Шаг %d из %d. %s' % (step + 1, len(STEPS), STEPS[step]))
        back, go, text = buttons(step, self.osm(), self.app())
        self.back.state(on_off(back))
        self.next.state(on_off(go))
        self.next.configure(text=text)
        (self.page_start, self.page_card, self.page_parts, self.page_look, self.page_regions, self.page_write,
         self.page_phone, self.page_done)[step]()

    def note(self, text, **kw):
        lab = self.ttk.Label(self.body, text=text, wraplength=800, justify='left', **kw)
        lab.pack(anchor='w', pady=4)
        return lab

    def go_back(self):
        self.show(prev_step(self.step, self.osm(), self.app()))

    def go_next(self):
        problem = self.problem()
        if problem:
            self.tip.configure(text=problem, foreground='#b00')
            return
        self.show(next_step(self.step, self.osm(), self.app()))

    def problem(self):
        """Why the step cannot be left (None: it can)."""
        return {1: lambda: None if self.drive else 'Выберите карту памяти.',
                2: lambda: self.room_problem(0), REGIONS: lambda: self.room_problem(self.maps_bytes())}.get(
            self.step, lambda: None)()

    def room_problem(self, maps):
        free = shutil.disk_usage(self.drive).free + vbundle.folder_bytes(os.path.join(self.drive, vbundle.SUB))
        return space_problem(vbundle.size(self.src, self.kept(), self.sets()) + maps, free)

    def kept(self):
        return {p for p, v in self.keep.items() if v.get()}

    def sets(self):
        return sets_of(self.theme.get(), self.accent.get())

    # 1. the start
    def page_start(self):
        self.note('Программа запишет на карту памяти VestaHome и программы для него (набор %s). Затем карту вставляют '
                  'в ГУ — установка идёт сама при включении.' % vbundle.read(self.text)[0])
        self.note('Понадобится SD-карта (лучше та, что стоит в ГУ) и устройство для чтения карт в ПК. Файлы на карте '
                  'остаются; набор занимает папки VestaBundle и UPDATE, тестовые игры RetroCE — папку ROMs.')
        self.tip = self.note('')

    # 2. the card
    def page_card(self):
        self.note('Выберите карту памяти (съёмные диски этого ПК):')
        self.cards = self.tk.Listbox(self.body, height=8, font=('Consolas', 11), exportselection=False)
        self.cards.pack(fill='x')
        self.cards.bind('<<ListboxSelect>>', self.card_picked)
        row = self.ttk.Frame(self.body)
        row.pack(anchor='w', pady=6)
        self.ttk.Button(row, text='Обновить список', command=self.list_cards).pack(side='left')
        self.ttk.Button(row, text='Другая папка…', command=self.pick_folder).pack(side='left', padx=6)
        self.tip = self.note('')
        self.list_cards()

    def list_cards(self):
        self.found = maps_app.removable_drives()
        self.cards.delete(0, 'end')
        rows = drive_rows(self.found, lambda d: shutil.disk_usage(d).free, vbundle.on_card)
        for row in rows:
            self.cards.insert('end', row)
        self.tip.configure(text=cards_tip(rows), foreground='')

    def card_picked(self, _):
        sel = self.cards.curselection()
        self.set_drive(self.found[sel[0]] if sel else self.drive)

    def pick_folder(self):
        self.set_drive(self.tk.filedialog.askdirectory() or self.drive)

    def set_drive(self, drive):
        self.drive = drive
        self.tip.configure(text='Выбрано: %s' % drive if drive else '', foreground='')

    # 3. the parts
    def page_parts(self):
        self.note('VestaHome ставится всегда. Отметьте, что поставить вместе с ним:')
        self.ttk.Checkbutton(self.body, text='VestaHome (оболочка, обязательно)', state='disabled',
                             variable=self.tk.BooleanVar(value=True)).pack(anchor='w', pady=2)
        for p, title, size in part_rows(self.text):
            self.ttk.Checkbutton(self.body, text='%s — %s' % (title, size), variable=self.keep[p],
                                 command=self.parts_changed).pack(anchor='w', pady=2)
        self.tip = self.note('')
        self.parts_changed()

    def parts_changed(self):
        self.tip.configure(text='Всего: %s, на карте %s' % (human(vbundle.size(self.src, self.kept())), self.drive),
                           foreground='')

    # 4. the look
    def page_look(self):
        self.note('Тема и цвет акцента VestaHome. Потом их можно сменить на ГУ: «Настройки → Экран → Тема».')
        cols = self.ttk.Frame(self.body)
        cols.pack(fill='x', pady=4)
        left, right = self.ttk.LabelFrame(cols, text='Тема'), self.ttk.LabelFrame(cols, text='Цвет акцента')
        left.pack(side='left', fill='both', expand=True, padx=(0, 8))
        right.pack(side='left', fill='both', expand=True)
        self.swatches = []   # (kept: Tk drops an image nobody holds)
        self.theme_choices(left)
        self.accent_choices(right)
        self.tip = self.note('')
        self.look_changed()

    def theme_choices(self, box):
        for value, title in theme_rows(vbundle.themes(self.text)):
            self.choice(box, title, value, self.theme, '')

    def accent_choices(self, box):
        for code, title, colour in accent_rows():
            self.choice(box, ' ' + title, code, self.accent, self.swatch(colour))

    def choice(self, box, title, value, var, image):
        self.ttk.Radiobutton(box, text=title, value=value, variable=var, image=image, compound='left',
                             command=self.look_changed).pack(anchor='w', padx=8, pady=3)

    def swatch(self, colour):
        """A square of the colour in a grey frame (Платина on the light window); '' - none."""
        if not colour:
            return ''
        img = self.tk.PhotoImage(width=16, height=16)
        img.put('#8a8a8a', to=(0, 0, 16, 16))
        img.put(colour, to=(1, 1, 15, 15))
        self.swatches.append(img)
        return img

    def look_changed(self):
        self.tip.configure(text=look_tip(self.theme.get(), self.accent.get()), foreground='')

    # 5. the regions
    def page_regions(self):
        self.note('Карты для OSMapsCE: отметьте области в списке или щелчком на карте (можно ни одной — карты потом '
                  'запишет OSMCE-PC-Downloader). Обзорная карта страны добавится сама. На карте: колесо — ближе, '
                  'перетаскивание — сдвинуть; зелёные — уже на карте памяти.')
        cols = self.ttk.Frame(self.body)   # (the user 2026-12-07: the map beside the list, the window a little wider)
        cols.pack(fill='both', expand=True, pady=4)
        left = self.ttk.Frame(cols)
        left.pack(side='left', fill='both', expand=True)
        self.find = self.tk.StringVar()
        self.ttk.Entry(left, textvariable=self.find).pack(fill='x')
        self.find.trace_add('write', lambda *_: self.fill_regions())
        self.list = self.tk.Listbox(left, height=12, selectmode='multiple', exportselection=False)
        self.list.pack(fill='both', expand=True, pady=(4, 0))
        self.list.bind('<<ListboxSelect>>', self.regions_picked)
        self.regmap = maps_app.RegionMap(self.tk, cols, MAP_W, MAP_H, self.map_pick,
                                         lambda name: map_title(self.cat or {'regions': []}, name))
        self.regmap.canvas.pack(side='right', padx=(8, 0))
        if self.shapes is not None:
            self.regmap.show(self.shapes)
        self.ttk.Checkbutton(self.body, text='Камеры и опасности в выбранных областях (данные New Navitel)',
                             variable=self.cams).pack(anchor='w')
        self.tip = self.note('Загрузка списка областей…')
        if self.cat:
            self.fill_regions()
        else:
            threading.Thread(target=self.load_catalog, daemon=True).start()

    def load_catalog(self):   # (its thread)
        try:
            self.news.put(('catalog', maps_app.load_catalog()))
        except (OSError, ValueError) as e:
            self.news.put(('tip', 'Список областей не загружен (%s): можно записать без карт.' % e))
            return
        try:
            shapes = maps_app.load_outlines()
        except (OSError, ValueError):
            shapes = {}   # (no map: the list alone)
        self.news.put(('outlines', shapes))

    def fill_regions(self):
        self.shown = region_list(self.cat, self.find.get())
        self.list.delete(0, 'end')
        states = map_states(self.cat, self.drive)
        for r in self.shown:
            self.list.insert('end', region_row(self.cat, r, states[r['name']]))
        for i in picked_rows(self.shown, self.chosen):
            self.list.selection_set(i)
        self.regions_said()

    def regions_picked(self, _):
        sel = set(self.list.curselection())
        for i, r in enumerate(self.shown):
            (self.chosen.add if i in sel else self.chosen.discard)(r['name'])
        self.regions_said()

    def fresh(self):
        return fresh_names(map_states(self.cat, self.drive), self.chosen) if self.cat else []

    def jobs(self):
        return region_jobs(self.cat, self.chosen, maps_app.overview_date(self.drive), maps_app.trunk_date(self.drive),
                           self.fresh()) if self.cat else ([], [])

    def maps_bytes(self):
        return jobs_bytes(self.jobs()[0])

    def regions_said(self):
        self.tip.configure(text=chosen_text(len(self.chosen), len(self.fresh()), self.maps_bytes()), foreground='')
        if self.cat:
            self.regmap.paint(self.chosen, map_states(self.cat, self.drive))

    def map_pick(self, name):   # a click on the map: the region picked or let go, the list with it
        if name in {r['name'] for r in (self.cat or {'regions': []})['regions']}:
            self.chosen = maps_app.toggled(self.chosen, name)
            self.fill_regions()

    # 6. the writing
    def page_write(self):
        self.what = self.note('Запись…')
        self.bar = self.ttk.Progressbar(self.body, maximum=1.0)
        self.bar.pack(fill='x', pady=8)
        self.tip = self.note('')
        self.stop_button = self.ttk.Button(self.body, text='Остановить', command=self.stop.set)
        self.stop_button.pack(anchor='w')
        self.back.state(['disabled'])
        self.stop.clear()
        self.same = 0
        jobs, self.missing = self.jobs() if self.osm() else ([], [])
        fresh = self.fresh() if self.osm() else []
        self.maps_written = bool(jobs or fresh)
        threading.Thread(target=write_all, args=(self.src, self.drive, self.kept(), self.sets(), self.cat, jobs,
                                                 self.cams.get(), self.news, self.stop, fresh), daemon=True).start()

    # 7. the phone
    def page_phone(self):
        self.note('Карта записана. Музыку YouTube, YouTube и VK Видео плеер BoomboxCE играет через телефон: на нём нужно '
                  'приложение BoomboxCE Phone %s (Android 8 и новее). Не нужно — нажмите «Далее».'
                  % phone.version_of(self.apk))
        self.note('1. Подключите телефон кабелем к ПК, разблокируйте и в шторке выберите «Передача файлов».')
        self.phones = self.tk.Listbox(self.body, height=3, font=('Segoe UI', 10), exportselection=False)
        self.phones.pack(fill='x')
        row = self.ttk.Frame(self.body)
        row.pack(anchor='w', pady=6)
        for text, do in (('Найти телефон', self.find_phones), ('Скопировать на телефон', self.copy_apk),
                         ('Открыть папку с файлом', lambda: os.startfile(os.path.dirname(self.apk)))):
            self.ttk.Button(row, text=text, command=do).pack(side='left', padx=(0, 6))
        self.phone_tip = self.note('')
        self.note('2. На телефоне: «Файлы» («Проводник») → «Загрузки» (Download) → %s → «Установить». Старая версия '
                  'обновится, вход сохранится.' % os.path.basename(self.apk))
        self.note('3. Android спросит про неизвестные источники: «Настройки» → включите «Разрешить установку из этого '
                  'источника» → назад → «Установить». Мешает Play Защита: «Подробнее» → «Всё равно установить».')
        self.note('4. Откройте BoomboxCE Phone и нажмите «Запустить сервер».')
        self.find_phones()

    def phone_work(self, text, do, kind):
        self.on_phone_tip(text)
        threading.Thread(target=phone_job, args=(do, self.news, kind), daemon=True).start()

    def find_phones(self):
        self.phone_work('Ищу телефон…', phone.names, 'phones')

    def copy_apk(self):
        sel = self.phones.curselection()
        if not sel:
            return self.on_phone_tip(phones_tip(self.phones.size()))
        name = self.phones.get(sel[0])
        self.phone_work('Копирую…', lambda: copied_text(phone.copy_to(name, self.apk), name), 'phone_tip')

    def on_phones(self, names):
        if self.step != PHONE:
            return
        self.phones.delete(0, 'end')
        self.phones.insert('end', *names)
        if len(names) == 1:
            self.phones.selection_set(0)
        self.on_phone_tip(phones_tip(names))

    def on_phone_tip(self, text):
        if self.step == PHONE:
            self.phone_tip.configure(text=text)

    # 8. the end
    def page_done(self):
        self.note('Записано на %s. Что дальше:' % self.drive, font=('Segoe UI', 10, 'bold'))
        for i, s in enumerate(hu_steps(self.starter, self.maps_written), 1):
            self.note('%d. %s' % (i, s))
        self.tip = self.note(' '.join(t for t in (kept_text(self.same), done_tip(self.missing)) if t))

    # the news of the threads
    def poll(self):
        while not self.news.empty():
            kind, arg = self.news.get()
            getattr(self, 'on_' + kind)(arg)
        self.root.after(100, self.poll)

    def on_progress(self, part):
        self.bar['value'] = part

    def on_status(self, text):
        self.what.configure(text=text)

    def on_tip(self, text):
        self.tip.configure(text=text)

    def on_catalog(self, cat):
        self.cat = cat if self.step == REGIONS or not self.cat else self.cat
        self.fill_regions() if self.step == REGIONS else None

    def on_outlines(self, shapes):
        self.shapes = shapes
        if self.step == REGIONS:
            self.regmap.show(shapes)
            self.regions_said()

    def on_done(self, starter):
        self.starter = starter
        self.show(next_step(WRITE, self.osm(), self.app()))

    def on_kept(self, n):
        self.same = n
        self.tip.configure(text=kept_text(n))

    def on_error(self, text):
        self.tip.configure(text=text + ' «Продолжить» — записать дальше (что уже записано, заново не пишется), '
                           '«Назад» — к выбору.', foreground='#b00')
        self.stop_button.configure(text='Продолжить', command=lambda: self.show(WRITE))
        self.back.state(['!disabled'])


def program_dir():
    return os.path.dirname(sys.executable) if getattr(sys, 'frozen', False) else HERE


def bundle_base():
    return getattr(sys, '_MEIPASS', HERE)


def icon_path(base):
    """The window's icon (make_icon.py's app.ico, in the exe beside the set); '' - not there."""
    p = os.path.join(base, 'app.ico')
    return p if os.path.isfile(p) else ''


if __name__ == '__main__':
    maps_app.use_bundled_roots()
    import tkinter
    import tkinter.filedialog   # noqa: F401 (Wizard.pick_folder)
    import tkinter.messagebox
    import tkinter.ttk
    src = vbundle.here(bundle_base())
    if not src:
        tkinter.Tk().withdraw()
        tkinter.messagebox.showerror(APP, 'Набора нет: соберите программу через build.bat.')
        sys.exit(1)
    Wizard(tkinter, tkinter.ttk, src).root.mainloop()
