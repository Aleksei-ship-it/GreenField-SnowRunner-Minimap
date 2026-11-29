"""Assemble the release payload and ZIP after a CMake build.

Usage (from repository root):
    python tools/package_release.py

Expects build output in build/dist and maps fetched by tools/fetch_maps.py.
"""

from __future__ import annotations

import shutil
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
BUILD_DIST = ROOT / "build" / "dist"
OUT_ROOT = ROOT / "dist"
PAYLOAD = OUT_ROOT / "SnowRunnerMiniMap-1.0.0"
ZIP = OUT_ROOT / "SnowRunnerMiniMap-1.0.0.zip"

REQUIRED = [
    "SnowLoader.asi",
    "MiniMapLauncher.exe",
    "SnowLoader/imgui.dll",
    "SnowLoader/DejaVuSans.ttf",
]


def main() -> None:
    missing = [p for p in REQUIRED if not (BUILD_DIST / p).is_file()]
    if missing:
        raise SystemExit("Build output missing: " + ", ".join(missing))

    maps = ROOT / "assets" / "SnowLoader" / "maps"
    if not any(maps.glob("*.jpg")):
        raise SystemExit("No maps found. Run: python tools/fetch_maps.py")

    if PAYLOAD.exists():
        shutil.rmtree(PAYLOAD)
    PAYLOAD.mkdir(parents=True)

    for relative in REQUIRED:
        target = PAYLOAD / relative
        target.parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(BUILD_DIST / relative, target)

    shutil.copytree(maps, PAYLOAD / "SnowLoader" / "maps")
    shutil.copy2(ROOT / "CREDITS.txt", PAYLOAD / "CREDITS.txt")
    shutil.copy2(ROOT / "NOTICE.txt", PAYLOAD / "NOTICE.txt")
    shutil.copy2(ROOT / "INSTALL.md", PAYLOAD / "INSTALL.txt")
    (PAYLOAD / "tools").mkdir(parents=True, exist_ok=True)
    for script in ("install.ps1", "install.bat", "uninstall.ps1", "uninstall.bat"):
        shutil.copy2(ROOT / "tools" / script, PAYLOAD / "tools" / script)

    if ZIP.exists():
        ZIP.unlink()
    shutil.make_archive(str(ZIP.with_suffix("")), "zip", OUT_ROOT, PAYLOAD.name)
    print(f"Created {ZIP.relative_to(ROOT)} ({ZIP.stat().st_size // 1024} KB)")


if __name__ == "__main__":
    main()
