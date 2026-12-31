# TriShot

Скриншоты на BlackBerry 10 тапом тремя пальцами, в любом приложении и в любой момент. Для телефонов, у которых не работают кнопки громкости.

*Screenshots on BlackBerry 10 by a tap with three fingers. English version below.*

## Возможности

- **Тап тремя пальцами сразу** — и снимок готов. Кадр берётся в момент касания третьего пальца, пока приложение ещё не отреагировало.
- Снимки лежат вместе с фотографиями камеры: `shared/camera/IMG_ГГГГММДД_ЧЧММСС.png`.
- Окно TriShot можно закрыть: служба работает без него и рассчитана на запуск вместе с телефоном.
- Вибрация и звук затвора включаются в настройках. Там же кнопка «Снимок через 5 секунд».
- Окно переведено на 26 языков и открывается на языке телефона: английский, арабский, венгерский, вьетнамский, греческий, индонезийский, испанский, итальянский, китайский (упрощённый и традиционный), корейский, малайский, немецкий, нидерландский, персидский, польский, португальский, румынский, русский, тайский, турецкий, украинский, французский, хинди, чешский, японский. Нашли ошибку в переводе — напишите в [issues](https://github.com/Computershik73/TriShot-bb10/issues), все тексты лежат в `ui/strings.txt`.

Свайп тремя пальцами, долгое касание, четыре пальца и быстрый набор текста снимка не вызывают.

## Установка

**Root обязателен**, и для установки, и для работы. Нужен телефон с BlackBerry 10.3 и [AutoRoot](https://bb10.root.sx) с файлом `use.root` (`use.berrycore` не нужен):

- пакет не подписан, а серверы подписи BlackBerry закрыты, поэтому без root телефон его не поставит;
- касания в чужих приложениях и весь экран система даёт читать только root.

1. Включите режим разработчика: «Настройки» → «Безопасность и конфиденциальность» → «Режим разработки».
2. Скачайте `TriShot-<версия>.bar` со страницы [Releases](https://github.com/Computershik73/TriShot-bb10/releases) и клонируйте репозиторий.
3. Подключите телефон к компьютеру по USB. На нём должен работать SSH для root (`use.sshd`).
4. В Git Bash:

```sh
export TRISHOT_KEY=~/id_rsa4x      # ключ root телефона
bash tools/install.sh TriShot-<версия>.bar
```

5. Откройте TriShot, разрешите работу в фоне и дождитесь надписи «Работает».

## Что проверено

На BlackBerry Leap с 10.3.3. На других телефонах не пробовали.

- Работает: тап тремя пальцами на рабочем столе, когда TriShot свёрнут, и на экране блокировки. Закрытую службу таймер поднял сам.
- Ещё не проверено: запуск службы после перезагрузки, поворот снимков в альбомной ориентации.

## Что важно знать

- Приложение под пальцами эти касания тоже получает, поэтому тапайте по пустому месту.
- Координаты касаний только сравниваются в памяти и нигде не записываются.
- Системные окна с запросом разрешений на снимки не попадают.
- Если телефону не хватит памяти, система может закрыть службу. Таймер поднимет её снова в течение 10 минут. Если снимок нужен сразу, откройте TriShot.

## Как это работает

Обычному приложению BlackBerry 10 касания в чужих окнах не отдаёт. Но у оконной системы Screen есть история последних 512 касаний, `/dev/screen/input`, и root может её читать. Наблюдатель просматривает её до 25 раз в секунду (реже, если экрана не касаются или он погашен), узнаёт тап и снимает экран через `screen_read_display`.

Защита PathTrust не даёт root запускать сторонние программы, поэтому наблюдатель — сценарий для Python 3.2, который есть в самой системе.

| | |
|---|---|
| `src/root.py` | наблюдатель с правами root: история касаний, распознавание тапа, снимок |
| `src/trishot.c` | фоновая часть: запускает наблюдателя, вибрация, звук, журнал |
| `ui/` | окно настроек (Cascades) |
| `probe/` | пробники, которыми искали способ услышать касания |
| `tests/test_root.py` | проверка наблюдателя на компьютере |
| `tools/` | сборка, упаковка и установка |

Сборка: `bash tools/build.sh`. Нужны NDK BlackBerry 10.3.1 (`BBNDK_ROOT`) и Python с Pillow.
Тесты: `python tests/test_root.py`.

## English

TriShot takes a screenshot of BlackBerry 10 when you tap the screen with three fingers at once, in any app and at any moment. It is meant for phones whose volume keys are broken: no keys, no menus, no pulling down the shade.

### Features

- **Tap with three fingers at once** and the screenshot is taken. The picture is captured as the third finger lands, before the app under your fingers has reacted.
- Screenshots are saved with the camera's pictures: `shared/camera/IMG_YYYYMMDD_HHMMSS.png`.
- You can close the TriShot window. The service runs without it and is designed to start with the phone.
- Vibration and a shutter sound can be switched on or off. There is also a "Screenshot in 5 seconds" button.
- The window follows the phone's language. It is translated into 26: Arabic, Chinese (Simplified and Traditional), Czech, Dutch, English, French, German, Greek, Hindi, Hungarian, Indonesian, Italian, Japanese, Korean, Malay, Persian, Polish, Portuguese, Romanian, Russian, Spanish, Thai, Turkish, Ukrainian and Vietnamese. The translations have not been checked by native speakers: corrections are welcome in the [issues](https://github.com/Computershik73/TriShot-bb10/issues), and all the texts are in `ui/strings.txt`.

A swipe with three fingers, a long touch, four fingers and fast typing do not take a screenshot.

### Is root required?

**Yes, both to install TriShot and to run it.** You need BlackBerry 10.3 and [AutoRoot](https://bb10.root.sx) with its `use.root` file (`use.berrycore` is not needed):

- the package is unsigned and BlackBerry's signing servers are gone, so a phone without root will not install it;
- only root may read touches made in other apps and the contents of the whole screen.

### Installation

1. Turn on Development Mode: Settings > Security and Privacy > Development Mode.
2. Download `TriShot-<version>.bar` from [Releases](https://github.com/Computershik73/TriShot-bb10/releases) and clone this repository.
3. Connect the phone to the computer by USB. SSH for root must be running on the phone (AutoRoot's `use.sshd`).
4. In Git Bash:

```sh
export TRISHOT_KEY=~/id_rsa4x      # the phone's root key
bash tools/install.sh TriShot-<version>.bar
```

5. Open TriShot, allow it to run in the background and wait until it says "On".

To update, install the newer package the same way; the settings are kept. To remove TriShot, delete it from the home screen like any other app.

### What has been tested

On a BlackBerry Leap with 10.3.3 only.

- Works: a tap with three fingers on the home screen while TriShot is minimised, and on the lock screen. The timer brought a closed service back by itself.
- Not tried yet: the service starting after a reboot, and the rotation of screenshots taken in landscape.

### Good to know

- The app under your fingers receives the touches too, so tap an empty place.
- Touch positions are only compared in memory. They are never written down or sent anywhere, and TriShot does not ask for Internet access.
- The system's own permission dialogs do not appear in screenshots.
- If the phone runs out of memory, the system may close the service. A timer brings it back within 10 minutes. If you need a screenshot at once, open TriShot.

### Troubleshooting

| The window says | What to do |
|---|---|
| Starting… | Wait a few seconds. In version 0.1.0.5 it stays so on phones without `use.berrycore`: install a newer version. If a newer one stays so, check that TriShot is allowed to run in the background. |
| No root access | Check that AutoRoot is installed and `/var/rootdata/use.root` exists. |
| Does not work with this system version | The reason is shown below it. Tap "Copy the log" and paste it into an [issue](https://github.com/Computershik73/TriShot-bb10/issues) with your phone's model and system version. |

### How it works

BlackBerry 10 does not give an ordinary app the touches made in other apps' windows. Its windowing system, Screen, does keep a history of the last 512 touches in `/dev/screen/input`, which root may read. A watcher running as root looks at it up to 25 times a second (less often when nobody touches the screen or it is off), recognises the tap and reads the display with `screen_read_display`. Reading the history takes nothing away from other apps.

The PathTrust guard does not let root run programs that are not the system's own, so the watcher is a script for the Python 3.2 that BlackBerry 10 itself has.

| | |
|---|---|
| `src/root.py` | the watcher that runs as root: the history of touches, recognising the tap, the picture |
| `src/trishot.c` | the background part: starts the watcher, vibration, sound, log |
| `ui/` | the settings window (Cascades) |
| `probe/` | small programs used to find a way to hear the touches |
| `tests/test_root.py` | tests of the watcher, run on a computer |
| `tools/` | building, packaging and installing |

### Building

`bash tools/build.sh` in Git Bash on Windows makes `build/TriShot-<version>.bar`. It needs BlackBerry's NDK 10.3.1 (`BBNDK_ROOT` says where it is) and Python with Pillow.

Tests: `python tests/test_root.py`.

### Author and licence

Computershik: [Telegram channel @cmplog](https://t.me/cmplog). Licence: GPL-3.0. The background part and the packager follow `megler-push` from [Megler](https://github.com/Computershik73/megler-bb10).

## Автор и лицензия

Computershik: [Telegram-канал @cmplog](https://t.me/cmplog). Лицензия GPL-3.0.

Фоновая часть и упаковщик сделаны по образцу `megler-push` из [Megler](https://github.com/Computershik73/megler-bb10).
