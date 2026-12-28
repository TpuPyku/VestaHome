"""vbundle.py - VestaHome's set onto the card (the user 2026-12-04): VestaSetup carries it in bundle\\VestaBundle\\ (made
by VestaHome/tools/make_bundle_payload.py when the app is built) and writes it to <card>\\VestaBundle\\ - all its parts or
the chosen ones (bundle.txt cut to them; VestaHome itself always) - into VestaBundle.new first, every file of bundle.txt
read back against its CRC-32, then in place of the old set (its result.txt goes with it: the new set is installed anew),
and the installer as <card>\\UPDATE\\Updater.exe, the file the stock shell's "Навигация" runs (it asks "Установить?" and
arms the boot job). An Updater.exe not ours (no VestaHome installer's version mark) is kept: VestaHome's own update
screen offers the set then, or VestaHomeInstall by hand. VestaHome's theme and accent chosen go as set= lines of
bundle.txt (the installer puts them into VestaHome.ini).
Again (the user 2026-12-07): a file already right on the card (its size and CRC as its line says) - in the old set or
in the VestaBundle.new a stopped write left - is kept, not written again (moved into the new set only once the files
written are checked); a folder held a while (the antivirus checks the new exes, Explorer open there) waited for.
"""
import os
import shutil
import stat
import time
import zlib

SUB = 'VestaBundle'
MARK = b'VHINSTVER:'
INSTALLER = 'VestaHomeInstall.exe'
ALWAYS = (INSTALLER, 'VestaHomeInstall.sig')   # VestaHome: in every set
SKINS = 'ResidentFlash\\VHContent\\Skin\\'   # the themes: a folder each there
CARD = 'SDMemory\\'   # the memory card itself, in the set's places
TRIES, PAUSE = 20, 0.5   # a folder held: waited for 10 s


class SetError(Exception):
    """kind: 'crc' (arg: the file), 'room' (arg: MB needed), 'busy' (arg: the path held) - the app says it in its
    language."""
    def __init__(self, kind, arg=''):
        super().__init__(kind, arg)
        self.kind, self.arg = kind, arg


def set_at(folder):
    """The folder when a set is there (its bundle.txt); None - not."""
    return folder if os.path.isfile(os.path.join(folder, 'bundle.txt')) else None


def here(base):
    """The set the app carries (base\\bundle\\VestaBundle); None - an app without it."""
    return set_at(os.path.join(base, 'bundle', SUB))


def read(text):
    """bundle.txt: (its version or None, [(crc, size, where)])."""
    version, files = None, []
    for line in text.splitlines():
        if line.startswith('version='):
            version = line[8:].strip() or None
        elif line.startswith('file='):
            crc, size, where = line[5:].split(' ', 2)
            files.append((int(crc, 16), int(size), where.strip()))
    return version, files


def text_of(src):
    with open(os.path.join(src, 'bundle.txt'), encoding='utf-8', errors='replace', newline='') as f:
        return f.read()


def read_file(src):
    return read(text_of(src))


def on_card(drive):
    """The version of the set on the card; None - none there."""
    b = set_at(os.path.join(drive, SUB))
    return read_file(b)[0] if b else None


def parts(text):
    """[(part id, its files' bytes)] in the set's order."""
    got = []
    for line in text.splitlines():
        if line.startswith('part='):
            got.append((line[5:].strip(), 0))
        elif line.startswith('file=') and got:
            got[-1] = (got[-1][0], got[-1][1] + int(line[5:].split(' ', 2)[1]))
    return got


def themes(text):
    """The themes of the set: the folders of VHContent\\Skin its files are in, sorted."""
    got = {w[len(SKINS):].split('\\', 1)[0] for _, _, w in read(text)[1] if w.startswith(SKINS)
           and '\\' in w[len(SKINS):]}
    return sorted(got, key=str.lower)


def with_sets(text, sets):
    """bundle.txt with a set= line for each of sets ("key=value": VestaHome's theme, its accent)."""
    return text + ''.join('set=%s\r\n' % s for s in sets)


def subset(text, keep):
    """bundle.txt with the parts in keep only (each part's lines dropped with it); the rest as it was."""
    out, on = [], True
    for line in text.splitlines(True):
        if line.startswith('part='):
            on = line[5:].strip() in keep
        elif not line.startswith('file='):
            on = True
        if on:
            out.append(line)
    return ''.join(out)


def chosen(src, keep, sets=()):
    """The set's bundle.txt as it goes to the card: whole (keep None) or cut to the parts in keep, the sets added."""
    text = text_of(src)
    return with_sets(no_card(text if keep is None else subset(text, keep)), sets)


def card_files(src, keep=None):
    """[(crc, size, place on the card)] of the chosen parts' files that belong on the memory card itself (RetroCE's
    free games, ROMs\\): put there at once (the user 2026-12-28: they stayed in VestaBundle)."""
    text = text_of(src)
    return [(c, n, w[len(CARD):]) for c, n, w in read(text if keep is None else subset(text, keep))[1]
            if w.startswith(CARD)]


def no_card(text):
    """bundle.txt without the memory card's own files."""
    return ''.join(x for x in text.splitlines(True) if not (x.startswith('file=') and x.split(' ', 2)[2].startswith(CARD)))


def cards_to(drive, src, keep=None):
    """The card's own files onto it (those right already left alone)."""
    for want, n, w in card_files(src, keep):
        d = at(drive, w)
        if right(d, want, n):
            continue
        os.makedirs(os.path.dirname(d), exist_ok=True)
        shutil.copyfile(at(src, CARD + w), d)
        if not right(d, want, n):
            raise SetError('crc', w)


def size(src, keep=None, sets=()):
    """What writing the set takes: its (chosen) files, bundle.txt, VestaHome and the starter (the installer once more)."""
    text = chosen(src, keep, sets)
    files = sum(n for _, n, _ in read(text)[1] + card_files(src, keep))
    return files + len(text.encode('utf-8')) + sum(os.path.getsize(os.path.join(src, n)) for n in ALWAYS) + \
        os.path.getsize(os.path.join(src, INSTALLER))


def folder_bytes(path):
    return sum(os.path.getsize(os.path.join(r, f)) for r, _, fs in os.walk(path) for f in fs)


def crc(path):
    c = 0
    with open(path, 'rb') as f:
        for piece in iter(lambda: f.read(1 << 20), b''):
            c = zlib.crc32(piece, c)
    return c & 0xFFFFFFFF


def ours(path):
    """No file there, or one of VestaHome's installers (its version mark): ours to replace."""
    if not os.path.isfile(path):
        return True
    with open(path, 'rb') as f:
        return MARK in f.read()


def at(folder, where):
    return os.path.join(folder, *where.split('\\'))


def right(path, want, n):
    return os.path.isfile(path) and os.path.getsize(path) == n and crc(path) == want


def lines(src, text):
    """[(crc, size, where)] of the set's files of text and VestaHome's two."""
    return read(text)[1] + [(crc(at(src, n)), os.path.getsize(at(src, n)), n) for n in ALWAYS]


def found(files, folder):
    """{where: size} of the files right in folder already."""
    return {w: n for want, n, w in files if right(at(folder, w), want, n)}


def patient(do, path):
    """do(), again while the file system says it is held (TRIES times); SetError('busy', path) - held still."""
    for n in range(TRIES):
        try:
            return do()
        except PermissionError:
            if n == TRIES - 1:
                raise SetError('busy', path)
            time.sleep(PAUSE)


def writable(do, path, _exc=None):
    os.chmod(path, stat.S_IWRITE)
    do(path)


def remove(path):
    """The folder gone (its read-only files too)."""
    def gone():
        if os.path.exists(path):
            shutil.rmtree(path, onexc=writable)
    patient(gone, path)


def prune(folder, keep):
    """Every file in folder but those of keep (wheres) gone: a stopped write's leftovers, its bundle.txt."""
    for r, _, fs in os.walk(folder):
        for f in fs:
            p = os.path.join(r, f)
            if os.path.relpath(p, folder).replace(os.sep, '\\') not in keep:
                patient(lambda: writable(os.remove, p), p)


def move(wheres, old, new):
    for w in wheres:
        os.makedirs(os.path.dirname(at(new, w)), exist_ok=True)
        patient(lambda: os.rename(at(old, w), at(new, w)), at(old, w))


def copy_all(src, dst, text, tell, total, skip=()):
    """The set's files of text and VestaHome (but those of skip) into dst, then text as its bundle.txt."""
    done = 0
    os.makedirs(dst, exist_ok=True)
    for where in [w for _, _, w in read(text)[1]] + list(ALWAYS):
        if where in skip:
            continue
        s, d = at(src, where), at(dst, where)
        os.makedirs(os.path.dirname(d), exist_ok=True)
        shutil.copyfile(s, d)
        done += os.path.getsize(s)
        tell(done / total * 0.9, where.rsplit('\\', 1)[-1])
    with open(os.path.join(dst, 'bundle.txt'), 'w', encoding='utf-8', newline='') as f:
        f.write(text)


def check(dst, src, skip=()):
    """Every file of bundle.txt (and the installer's two; but those of skip) as it should be; SetError - the first that
    is not."""
    for want, n, where in lines(src, text_of(dst)):
        if where not in skip and not right(at(dst, where), want, n):
            raise SetError('crc', where)


def room(need, drive, free, kept):
    """True: the new set fits beside the old one; False: only with the old one gone first (kept: its bytes that stay);
    SetError: not even so."""
    have = free(drive)
    if need <= have:
        return True
    if need <= have + folder_bytes(os.path.join(drive, SUB)) - kept:
        return False
    raise SetError('room', need / 1e6)


def starter_to(drive, src):
    """The installer as the card's UPDATE\\Updater.exe (not written again when it is there); 'ok', or 'foreign' - an
    Updater.exe not ours there, kept."""
    starter, inst = os.path.join(drive, 'UPDATE', 'Updater.exe'), os.path.join(src, INSTALLER)
    if not ours(starter):
        return 'foreign'
    if not right(starter, crc(inst), os.path.getsize(inst)):
        os.makedirs(os.path.dirname(starter), exist_ok=True)
        shutil.copyfile(inst, starter)
        if crc(starter) != crc(inst):
            raise SetError('crc', 'UPDATE\\Updater.exe')
    return 'ok'


def write(src, drive, tell, free=lambda path: shutil.disk_usage(path).free, keep=None, sets=(), kept=None):
    """The set (keep: the parts chosen, None - all; sets: VestaHome's settings) onto the card; 'ok', or 'foreign' - the
    card's UPDATE\\Updater.exe is not ours, kept. tell(part 0..1, text); kept (a list): the wheres not written again
    added. SetError: nothing usable written (the old set kept whenever there was room for both; VestaBundle.new kept
    but on a bad file: written on from there next time)."""
    old, new = os.path.join(drive, SUB), os.path.join(drive, SUB + '.new')
    text = chosen(src, keep, sets)
    files = lines(src, text)
    here = found(files, new)
    prune(new, here)
    there = found([f for f in files if f[2] not in here], old)
    need = size(src, keep, sets) - sum(here.values()) - sum(there.values())
    late = there   # moved once the files written are right
    if not room(need, drive, free, sum(there.values())):
        move(there, old, new)
        remove(old)
        late = {}
    try:
        copy_all(src, new, text, tell, need, set(here) | set(there))
        check(new, src, late)
    except SetError:
        remove(new)
        raise
    move(late, old, new)
    check(new, src)
    remove(old)
    patient(lambda: os.rename(new, old), new)
    if kept is not None:
        kept.extend(list(here) + list(there))
    cards_to(drive, src, keep)
    got = starter_to(drive, src)
    tell(1.0, '')
    return got
