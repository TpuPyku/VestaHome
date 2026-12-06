"""vbundle.py - VestaHome's set onto the card (the user 2026-12-04): VestaSetup carries it in bundle\\VestaBundle\\ (made
by VestaHome/tools/make_bundle_payload.py when the app is built) and writes it to <card>\\VestaBundle\\ - all its parts or
the chosen ones (bundle.txt cut to them; VestaHome itself always) - into VestaBundle.new first, every file of bundle.txt
read back against its CRC-32, then in place of the old set (its result.txt goes with it: the new set is installed anew),
and the installer as <card>\\UPDATE\\Updater.exe, the file the stock shell's "Навигация" runs (it asks "Установить?" and
arms the boot job). An Updater.exe not ours (no VestaHome installer's version mark) is kept: VestaHome's own update
screen offers the set then, or VestaHomeInstall by hand. VestaHome's theme and accent chosen go as set= lines of
bundle.txt (the installer puts them into VestaHome.ini).
"""
import os
import shutil
import zlib

SUB = 'VestaBundle'
MARK = b'VHINSTVER:'
INSTALLER = 'VestaHomeInstall.exe'
ALWAYS = (INSTALLER, 'VestaHomeInstall.sig')   # VestaHome: in every set
SKINS = 'ResidentFlash\\VHContent\\Skin\\'   # the themes: a folder each there


class SetError(Exception):
    """kind: 'crc' (arg: the file), 'room' (arg: MB needed) - the app says it in its language."""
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
    return with_sets(text if keep is None else subset(text, keep), sets)


def size(src, keep=None, sets=()):
    """What writing the set takes: its (chosen) files, bundle.txt, VestaHome and the starter (the installer once more)."""
    text = chosen(src, keep, sets)
    files = sum(n for _, n, _ in read(text)[1])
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


def copy_all(src, dst, text, tell, total):
    """The set's files of text and VestaHome into dst, then text as its bundle.txt."""
    done = 0
    for where in [w for _, _, w in read(text)[1]] + list(ALWAYS):
        s, d = os.path.join(src, *where.split('\\')), os.path.join(dst, *where.split('\\'))
        os.makedirs(os.path.dirname(d), exist_ok=True)
        shutil.copyfile(s, d)
        done += os.path.getsize(s)
        tell(done / total * 0.9, where.rsplit('\\', 1)[-1])
    with open(os.path.join(dst, 'bundle.txt'), 'w', encoding='utf-8', newline='') as f:
        f.write(text)


def check(dst, src):
    """Every file of bundle.txt (and the installer's two) as it should be; SetError - the first that is not."""
    for want, n, where in read_file(dst)[1]:
        p = os.path.join(dst, *where.split('\\'))
        if not os.path.isfile(p) or os.path.getsize(p) != n or crc(p) != want:
            raise SetError('crc', where)
    for name in ALWAYS:
        if crc(os.path.join(dst, name)) != crc(os.path.join(src, name)):
            raise SetError('crc', name)


def room(need, drive, free):
    """True: the new set fits beside the old one; False: only with the old one gone first; SetError: not even so."""
    have = free(drive)
    if need <= have:
        return True
    if need <= have + folder_bytes(os.path.join(drive, SUB)):
        return False
    raise SetError('room', need / 1e6)


def write(src, drive, tell, free=lambda path: shutil.disk_usage(path).free, keep=None, sets=()):
    """The set (keep: the parts chosen, None - all; sets: VestaHome's settings) onto the card; 'ok', or 'foreign' - the
    card's UPDATE\\Updater.exe
    is not ours, kept. tell(part 0..1, text). SetError: nothing usable written (the old set kept whenever there was
    room for both)."""
    old, new = os.path.join(drive, SUB), os.path.join(drive, SUB + '.new')
    text, need = chosen(src, keep, sets), size(src, keep, sets)
    shutil.rmtree(new, ignore_errors=True)
    if not room(need, drive, free):
        shutil.rmtree(old, ignore_errors=True)
    try:
        copy_all(src, new, text, tell, need)
        check(new, src)
    except Exception:
        shutil.rmtree(new, ignore_errors=True)
        raise
    shutil.rmtree(old, ignore_errors=True)
    os.rename(new, old)
    starter = os.path.join(drive, 'UPDATE', 'Updater.exe')
    got = 'foreign'
    if ours(starter):
        os.makedirs(os.path.dirname(starter), exist_ok=True)
        shutil.copyfile(os.path.join(src, INSTALLER), starter)
        if crc(starter) != crc(os.path.join(src, INSTALLER)):
            raise SetError('crc', 'UPDATE\\Updater.exe')
        got = 'ok'
    tell(1.0, '')
    return got
