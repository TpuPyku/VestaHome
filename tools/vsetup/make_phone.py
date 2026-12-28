"""The folder "Для телефона" of VestaHome-Setup: BoomboxCE Phone's release APK named by its version, and how to install it.

    python make_phone.py <the program's folder>
"""
import os
import re
import shutil
import sys

import phone

HERE = os.path.dirname(os.path.abspath(__file__))
APP = os.path.join(HERE, '..', '..', '..', 'BoomboxCE-Phone', 'app')
TEXT = '''BoomboxCE Phone %s — приложение для телефона (Android 8 и новее)

Через него плеер BoomboxCE на ГУ играет YouTube Music, YouTube и VK Видео.
Старая версия обновится, вход в аккаунт сохранится.

1. Скопируйте файл BoomboxCE-Phone-%s.apk на телефон (это умеет VestaHome-Setup, шаг «Телефон») или отправьте
   его себе в мессенджере.
2. На телефоне откройте «Файлы» («Проводник») → «Загрузки» (Download) и нажмите на файл.
3. Android спросит про неизвестные источники: «Настройки» → включите «Разрешить установку из этого источника» →
   вернитесь назад → «Установить».
4. Если мешает Play Защита: «Подробнее» → «Всё равно установить».
5. Откройте BoomboxCE Phone и нажмите «Запустить сервер».

Разрешение из пункта 3 после установки можно выключить.

С версии 0.6.5 приложение само находит новую версию и предлагает её скачать: файл больше копировать не нужно.
В первый раз Android попросит разрешить установку самому BoomboxCE Phone.
'''


def version(gradle):
    return re.search(r'versionName\s*=\s*"([0-9.]+)"', gradle).group(1)


def make(out, app=APP):
    apk = os.path.join(app, 'build', 'outputs', 'apk', 'release', 'app-release.apk')
    with open(os.path.join(app, 'build.gradle.kts'), encoding='utf-8') as f:
        ver = version(f.read())
    d = os.path.join(out, phone.FOLDER)
    shutil.rmtree(d, ignore_errors=True)
    os.makedirs(d)
    shutil.copyfile(apk, os.path.join(d, '%s%s.apk' % (phone.NAME, ver)))
    with open(os.path.join(d, 'Как установить.txt'), 'w', encoding='utf-8-sig', newline='\r\n') as f:
        f.write(TEXT % (ver, ver))
    return ver


if __name__ == '__main__':
    print('make_phone: BoomboxCE Phone %s' % make(sys.argv[1]))
