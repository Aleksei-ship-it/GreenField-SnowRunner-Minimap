# GreenField SnowRunner Minimap — страница Nexus Mods

**Game:** SnowRunner  
**Mod title:** GreenField SnowRunner Minimap  
**Version:** 1.0.0  
**Category:** Tools / UI / Maps  
**Tags:** minimap, ui, offline, singleplayer, russian, qol  
**Requirement:** none (standalone ASI + launcher, DX11)  
**Archive:** `SnowRunnerMiniMap-1.0.0.zip`

---

## RU — краткое описание

Офлайн-миникарта прямо в кадре SnowRunner. Вся карта уровня видна сразу, `+`/`-` приближают, а карта следует за грузовиком. Точные координаты и курс по движению. Только одиночная игра, без сети и без подмены системных DLL.

![GreenField SnowRunner Minimap — полная карта](assets/screenshots/dashboard-full.png)

![GreenField SnowRunner Minimap — масштаб и грузовик](assets/screenshots/dashboard-zoom.png)

## RU — полное описание

### Что умеет

- Оверлей рисуется через `IDXGISwapChain::Present` и ImGui **внутри игрового кадра** — без отдельного окна поверх игры.
- По умолчанию открыта вся карта текущего уровня; `+` приближает, `-` возвращает общий вид.
- В приближенном режиме карта центрируется на грузовике.
- Показывает координаты и курс, вычисленный **по изменению координат** между опросами.
- Карты уровней вшиты в архив: во время игры мод не обращается к сети.
- Не трогает онлайн, не обходит античит, не подменяет `dxgi.dll`, `dinput8.dll` и `global.ini`.

### Управление

- `Ё` / `~` / `F9` — показать или скрыть карту;
- `+` / `-` — масштаб;
- `Ctrl+M` не используется.

### Установка

1. Распаковать архив в `SnowRunner/Sources/Bin`.
2. Запустить `tools/install.bat` (с бэкапом перезаписываемых файлов).
3. Играть только через `MiniMapLauncher.exe` и подтвердить UAC.

Удаление: `tools/uninstall.bat` — восстановит исходные файлы.

### Совместимость

Windows, DX11, одиночная игра. Мод только читает файлы игры/сохранений. Карты получены с MapRunner на этапе сборки; атрибуция — в `CREDITS.txt` архива.

### Поддержать

Мод бесплатный. Поддержка разработки: https://boosty.to/jopababki03  
Уровни 150 / 500 / 1500 ₽ и разовые донаты. Ни один уровень не даёт доступ к файлам мода.

---

## EN — short description

An offline minimap drawn inside the SnowRunner frame. The full level map is visible by default; `+` / `-` zoom in and the map follows the truck. Exact coordinates and movement-based heading. Single-player only, no network calls, no DLL proxying.

![GreenField SnowRunner Minimap — полная карта](assets/screenshots/dashboard-full.png)

![GreenField SnowRunner Minimap — масштаб и грузовик](assets/screenshots/dashboard-zoom.png)

## EN — full description

### Features

- The overlay is rendered through `IDXGISwapChain::Present` with ImGui — no separate topmost window.
- Full level map by default; zoom in with `+`, zoom out with `-`; the zoomed map follows the truck.
- Coordinates and heading derived from position deltas between polls.
- Level maps are bundled at build time from MapRunner; the game never goes online.
- No online bypass, no anti-cheat evasion, no `dxgi.dll` / `dinput8.dll` / `global.ini` replacement.

### Controls

`Ё` / `~` / `F9` — toggle; `+` / `-` — zoom. `Ctrl+M` is intentionally unused.

### Installation

1. Unzip into `SnowRunner/Sources/Bin`.
2. Run `tools/install.bat` (it backs up overwritten files).
3. Play only through `MiniMapLauncher.exe` and accept the UAC prompt.

Uninstall with `tools/uninstall.bat` to restore the original files.

### Support

Free mod. Optional support: https://boosty.to/jopababki03 — 150 / 500 / 1500 RUB per month plus one-time donations. No tier unlocks the mod files.
