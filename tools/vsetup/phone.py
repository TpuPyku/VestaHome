"""BoomboxCE's phone app (Android) onto a phone from VestaHome-Setup (the user 2026-12-28): the APK in the folder
"Для телефона" beside the program (make_phone.py), copied into the phone's Download over MTP. A phone has no drive
letter in Windows: the Explorer's own Shell.Application does it (pywin32). The owner installs it by hand."""
import glob
import os
import time

FOLDER = 'Для телефона'
NAME = 'BoomboxCE-Phone-'
DOWNLOADS = ('download', 'downloads', 'загрузки')
WAIT, PAUSE = 60, 0.5   # s: the copy waited for, between two looks


class PhoneError(Exception):
    pass


def apk_at(base):
    """The app's APK in base\\Для телефона; '' - none there."""
    got = sorted(glob.glob(os.path.join(glob.escape(os.path.join(base, FOLDER)), NAME + '*.apk')))
    return got[-1] if got else ''


def version_of(apk):
    return os.path.basename(apk)[len(NAME):-len('.apk')]


def folders(item):
    return [i for i in item.GetFolder.Items() if i.IsFolder]


def phones(shell):
    """[(name, item)] of "This PC"'s portable devices (a folder, but not of the file system)."""
    return [(i.Name, i) for i in shell.NameSpace(17).Items() if i.IsFolder and not i.IsFileSystem]


def download_of(phone):
    """The phone's Download folder; PhoneError - the phone shows no files yet."""
    for storage in folders(phone):
        for f in folders(storage):
            if f.Name.lower() in DOWNLOADS:
                return f
    raise PhoneError('Телефон не показывает файлы: разблокируйте его и выберите в шторке «Передача файлов».')


def there(folder, name):
    """name in the folder (Explorer may hide the extension)."""
    return any(i.Name in (name, os.path.splitext(name)[0]) for i in folder.GetFolder.Items() if not i.IsFolder)


def copy(shell, phone, apk, pump=lambda: None, clock=time.monotonic, sleep=time.sleep):
    """The APK into the phone's Download; 'same' - it was there already, 'ok' - copied. PhoneError - not."""
    name = os.path.basename(apk)
    folder = download_of(phone)
    if there(folder, name):
        return 'same'
    folder.GetFolder.CopyHere(apk)   # (goes on by itself, its messages pumped here)
    end = clock() + WAIT
    while clock() < end:
        pump()
        if there(download_of(phone), name):
            return 'ok'
        sleep(PAUSE)
    raise PhoneError('Файл не появился на телефоне. Не отключайте его и попробуйте ещё раз или скопируйте файл сами.')


def with_shell(do):
    """do(shell, pump) with this thread's COM."""
    import pythoncom
    import win32com.client
    pythoncom.CoInitialize()
    try:
        return do(win32com.client.Dispatch('Shell.Application'), pythoncom.PumpWaitingMessages)
    finally:
        pythoncom.CoUninitialize()


def names():
    return with_shell(lambda shell, _: [n for n, _ in phones(shell)])


def copy_to(name, apk):
    def go(shell, pump):
        for n, item in phones(shell):
            if n == name:
                return copy(shell, item, apk, pump)
        raise PhoneError('Телефон отключён: подключите его и нажмите «Найти телефон».')
    return with_shell(go)
