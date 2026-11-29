# Установка — GreenField SnowRunner Minimap

## 1. Установка

1. Скачайте `SnowRunnerMiniMap-1.0.0.zip` из [Releases](https://github.com/Aleksei-ship-it/GreenField-SnowRunner-Minimap/releases).
2. Распакуйте архив **в папку `SnowRunner/Sources/Bin`** (там лежит `SnowRunner.exe`).
3. Запустите `tools/install.bat` — он найдёт игру, сохранит бэкап всего, что перезаписывает, и установит мода. Если игра в нестандартном месте,.bat примет путь первым аргументом.
4. Запустите **`MiniMapLauncher.exe`**. Лаунчер сам запросит права администратора через UAC и перезапустит игру с модом.

**Не запускайте** `SnowRunner.exe`, Steam или Epic напрямую — оверлей будет неактивен.

## 2. Управление

| Клавиша | Действие |
|---|---|
| `Ё` / `~` (`VK_OEM_3`) / `F9` | показать/скрыть карту |
| `+` | приблизить |
| `-` | отдалить |

`Ctrl+M` намеренно не используется.

По умолчанию видна вся карта уровня. После приближения карта следует за грузовиком; минус возвращает общий вид.

## 3. Что именно ставится

В папку игры копируются только:

- `MiniMapLauncher.exe`
- `SnowLoader.asi`
- `SnowLoader/imgui.dll`
- `SnowLoader/DejaVuSans.ttf`
- `SnowLoader/maps/*.jpg`

Устаревшие `dxgi.dll`, `dinput8.dll`, `global.ini` и файлы заброшенного Factory Intel установщик не удаляет бесследно, а переносит в бэкап.

Состояние установки: `%LOCALAPPDATA%\GreenField\SnowRunnerMiniMap\install-state.json`.

## 4. Удаление

Запустите `tools/uninstall.bat`. Он восстановит исходные файлы из бэкапа и удалит состояние мода.

## 5. Диагностика

Лог: `SnowLoader/SnowLoader.log` в папке игры. Ожидаемые строки при нормальном запуске:

```text
Embedded DXGI overlay installed
Embedded overlay ready
Map loaded: level_us_01_01 (2048x2048)
```

Если чёрный экран или карта не видна — убедитесь, что игра запущена через лаунчер и что в папке игры нет старых `dxgi.dll` / `dinput8.dll`.
