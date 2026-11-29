"""Build-time asset fetcher for the offline SnowRunner minimap.

Downloads the public 4K terrain overviews once, downscales them to 2048px JPEG
and stores them inside the mod. This is a build-time tool only: the game itself
never touches the network.
"""

from __future__ import annotations

import io
import urllib.request
from concurrent.futures import ThreadPoolExecutor, as_completed
from pathlib import Path

from PIL import Image

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / "assets" / "SnowLoader" / "maps"
BASE = "https://cdn2.maprunner.info/terrainimages/{}_map.png"
HEADERS = {
    "Referer": "https://3d.maprunner.info/",
    "User-Agent": "Mozilla/5.0",
}

LEVELS = [
    "level_ru_02_01_crop", "level_ru_02_02", "level_ru_02_03", "level_ru_02_04",
    "level_ru_03_01", "level_ru_03_02", "level_ru_04_01", "level_ru_04_02",
    "level_ru_04_03", "level_ru_04_04", "level_ru_05_01", "level_ru_05_02",
    "level_ru_08_01", "level_ru_08_02", "level_ru_08_03", "level_ru_08_04",
    "level_ru_13_01", "level_ru_17_01", "level_ru_17_02",
    "level_us_01_01", "level_us_01_02", "level_us_01_03", "level_us_01_04_new",
    "level_us_02_01", "level_us_02_02_new", "level_us_02_03_new", "level_us_02_04_new",
    "level_us_03_01", "level_us_03_02", "level_us_04_01", "level_us_04_02",
    "level_us_06_01", "level_us_06_02", "level_us_07_01",
    "level_us_09_01", "level_us_09_02", "level_us_10_01", "level_us_10_02",
    "level_us_11_01", "level_us_11_02",
    "level_us_12_01", "level_us_12_02", "level_us_12_03", "level_us_12_04",
    "level_us_14_01", "level_us_14_02", "level_us_15_01", "level_us_15_02",
    "level_us_16_01", "level_us_16_02", "level_us_16_03",
    "level_us_18_01", "level_us_18_02",
    "level_us_19_01", "level_us_19_02", "level_us_19_03",
]


def fetch_one(level: str) -> tuple[str, int, str]:
    target = OUT / f"{level}.jpg"
    if target.exists() and target.stat().st_size > 100_000:
        return level, target.stat().st_size, "cached"

    request = urllib.request.Request(BASE.format(level), headers=HEADERS)
    with urllib.request.urlopen(request, timeout=120) as response:
        raw = response.read()

    image = Image.open(io.BytesIO(raw))
    image = image.convert("RGB")
    image.thumbnail((2048, 2048), Image.LANCZOS)
    image.save(target, "JPEG", quality=82, optimize=True)
    return level, target.stat().st_size, "downloaded"


def main() -> None:
    OUT.mkdir(parents=True, exist_ok=True)
    ok = 0
    failed: list[str] = []
    with ThreadPoolExecutor(max_workers=8) as pool:
        futures = {pool.submit(fetch_one, level): level for level in LEVELS}
        for future in as_completed(futures):
            level = futures[future]
            try:
                _, size, status = future.result()
                print(f"{level}: {status} {size // 1024} KB")
                ok += 1
            except Exception as exc:  # noqa: BLE001
                failed.append(level)
                print(f"{level}: FAILED {exc}")

    print(f"ready: {ok}/{len(LEVELS)}")
    if failed:
        raise SystemExit("failed: " + ", ".join(failed))


if __name__ == "__main__":
    main()
