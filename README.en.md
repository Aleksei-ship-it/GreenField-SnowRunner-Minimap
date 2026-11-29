# GreenField SnowRunner Minimap

**An offline in-game minimap for SnowRunner: the whole level, exact truck coordinates and heading — drawn inside the game frame.**

Free, single-player only. Optional support: https://boosty.to/jopababki03

## In-game screenshots

![Full level map with HUD](assets/screenshots/dashboard-full.png)

![Zoomed map and truck marker](assets/screenshots/dashboard-zoom.png)

## Features

- The map is rendered through `IDXGISwapChain::Present` with ImGui — no separate topmost window.
- Full level map by default; `+` / `-` zoom in, and the zoomed map follows the truck.
- Heading is calculated from coordinate deltas between polls.
- Read-only access to local game/save files. No runtime network calls.
- No online mode, no anti-cheat evasion, no replacement of `dxgi.dll`, `dinput8.dll` or `global.ini`.

## Controls

| Key | Action |
|---|---|
| `Ё` / `~` / `F9` | Show / hide the minimap |
| `+` | Zoom in |
| `-` | Zoom out |
| `Ctrl+M` | Intentionally unused |

## Run

1. Unzip into `SnowRunner/Sources/Bin`.
2. Start **`MiniMapLauncher.exe`**, not `SnowRunner.exe` directly.
3. Accept the UAC prompt — the launcher restarts itself elevated.

Installer with backup: `tools/install.bat`. Uninstaller with restore: `tools/uninstall.bat`.

Full guide: [docs/INSTALL.en.md](docs/INSTALL.en.md). Store pages: [docs/NEXUS.md](docs/NEXUS.md), [docs/CURSEFORGE.md](docs/CURSEFORGE.md), [docs/BOOSTY.md](docs/BOOSTY.md).

## Legal notes

Level maps were fetched from the MapRunner CDN **at build time** and bundled into the archive; the game itself never downloads anything. The memory scanner was inspired by the public SnowMap project. See [NOTICE.txt](NOTICE.txt) for third-party attribution.

## Support

The mod is always free. Support tiers: 150 / 500 / 1500 RUB per month, plus one-time donations. No tier unlocks mod files.
