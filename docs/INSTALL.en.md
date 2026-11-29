# Installation — GreenField SnowRunner Minimap

1. Download `SnowRunnerMiniMap-1.0.0.zip` from [Releases](https://github.com/Aleksei-ship-it/GreenField-SnowRunner-Minimap/releases).
2. Unzip it **into `SnowRunner/Sources/Bin`**, next to `SnowRunner.exe`.
3. Run `tools/install.bat`. It finds the game, backs up everything it overwrites and installs the mod. Pass the game path as the first argument if auto-detection fails.
4. Start **`MiniMapLauncher.exe`**. It requests elevation via UAC and launches the game with the overlay.

Do not start `SnowRunner.exe`, Steam or Epic directly — the overlay will not load.

## Controls

- `Ё` / `~` / `F9` — toggle the map;
- `+` — zoom in;
- `-` — zoom out.

`Ctrl+M` is intentionally unused. The full level is shown by default; after zooming the map follows the truck.

## Files touched

Only `MiniMapLauncher.exe`, `SnowLoader.asi`, `SnowLoader/imgui.dll`, `SnowLoader/DejaVuSans.ttf` and `SnowLoader/maps/*.jpg` are copied. Old `dxgi.dll`, `dinput8.dll`, `global.ini` and Factory Intel leftovers are moved to the backup instead of being silently deleted.

Install state: `%LOCALAPPDATA%\GreenField\SnowRunnerMiniMap\install-state.json`.

Uninstall with `tools/uninstall.bat` to restore the original files.

Log: `SnowLoader/SnowLoader.log`. A healthy start contains `Embedded DXGI overlay installed`, `Embedded overlay ready` and `Map loaded: ... (2048x2048)`.
