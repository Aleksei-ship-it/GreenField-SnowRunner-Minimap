# GreenField SnowRunner Minimap

**Офлайн-миникарта для SnowRunner: вся карта уровня, точные координаты и курс грузовика — прямо в кадре игры.**

Мод бесплатный, только для одиночной игры. Поддержка разработки — на Boosty: https://boosty.to/jopababki03

### Как выглядит в игре

![Вся карта уровня с HUD](assets/screenshots/dashboard-full.png)

![Приближение и маркер грузовика](assets/screenshots/dashboard-zoom.png)

---

## RU

### Что делает

- Показывает карту текущего уровня **внутри игрового кадра**, отдельным окном ничего не открывается.
- По умолчанию видна **вся карта уровня**; `+` и `-` приближают, после приближения карта следует за грузовиком.
- Отображает текущие координаты и **курс, вычисленный по изменению координат** между опросами, а не по знаку вектора.
- Работает только с локальными файлами игры и сохранениями. Сеть во время игры не используется.
- Не трогает онлайн-режим, не обходит античит, не подменяет `dxgi.dll`, `dinput8.dll` и `global.ini`.

### Управление

| Клавиша | Действие |
|---|---|
| `Ё` / `~` / `F9` | Показать или скрыть миникарту |
| `+` | Приблизить |
| `-` | Отдалить |
| `Ctrl+M` | **Не используется** |

### Запуск

1. Распаковать архив в папку игры `SnowRunner/Sources/Bin`.
2. Запустить **`MiniMapLauncher.exe`** (не `SnowRunner.exe` напрямую).
3. Подтвердить UAC — лаунчер сам перезапустится с правами администратора.

Установщик с бэкапом: `tools/install.bat`. Удаление с восстановлением: `tools/uninstall.bat`.

Подробная инструкция: [docs/INSTALL.md](docs/INSTALL.md). Тексты для площадок: [docs/NEXUS.md](docs/NEXUS.md), [docs/CURSEFORGE.md](docs/CURSEFORGE.md), [docs/BOOSTY.md](docs/BOOSTY.md).

### Совместимость и лицензия

- Офлайн-одиночка, Windows, DX11, MSVC-сборка.
- Карты уровней получены с CDN MapRunner **на этапе сборки** и хранятся в архиве; в рантайме запросов нет.
- Адаптация поиска структур вдохновлена открытым проектом SnowMap. Сторонние компоненты и атрибуция описаны в [NOTICE.txt](NOTICE.txt).

### Поддержать

Мод всегда бесплатный. Если он полезен: **Boosty — https://boosty.to/jopababki03**. Уровни: 150 / 500 / 1500 ₽ в месяц и разовые донаты. Ни один уровень не открывает доступ к файлам мода.

---

## EN

An offline SnowRunner minimap drawn **inside the game frame**. The whole level map is visible by default; `+` / `-` zoom in and make the map follow the truck. Exact coordinates and heading are derived from position changes between polls, not from a sign bit.

Single-player only. No online bypass, no anti-cheat evasion, no `dxgi.dll` / `dinput8.dll` / `global.ini` replacement. The game never accesses the network because the mod does it.

Controls: `Ё` / `~` / `F9` — toggle, `+` / `-` — zoom. `Ctrl+M` is intentionally unused.

Run **`MiniMapLauncher.exe`** and accept the UAC prompt; do not start `SnowRunner.exe` directly. See [docs/INSTALL.en.md](docs/INSTALL.en.md).

Free mod. Optional support: https://boosty.to/jopababki03 — 150 / 500 / 1500 RUB per month plus one-time donations. No tier gates the mod files.
