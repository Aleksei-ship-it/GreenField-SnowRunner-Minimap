"""Build a gameplay-based promo frame with the GreenField minimap overlay.

The base raster is an official SnowRunner store screenshot (real in-game frame).
The overlay is drawn from the same level map that ships with the mod, so the
result shows the intended in-frame placement without launching the game.
"""

from __future__ import annotations

from io import BytesIO
from pathlib import Path
from urllib.request import urlopen

from PIL import Image, ImageDraw, ImageFont

ROOT = Path(__file__).resolve().parents[1]
MAP_CANDIDATES = (
    ROOT / "assets" / "SnowLoader" / "maps" / "level_us_01_01.jpg",
    ROOT.parents[1] / "offline-mods" / "mods" / "snowrunner-minimap" / "assets" / "SnowLoader" / "maps" / "level_us_01_01.jpg",
)
MAP = next((path for path in MAP_CANDIDATES if path.exists()), MAP_CANDIDATES[0])
FONT = ROOT / "assets" / "SnowLoader" / "DejaVuSans.ttf"
OUT = ROOT / "assets" / "screenshots" / "gameplay-with-map.png"

BASE_URL = (
    "https://shared.akamai.steamstatic.com/store_item_assets/steam/apps/1465360/"
    "ss_b1bb888101b715fa25f730741ab044afb4858ce6.1920x1080.jpg"
)

GREEN = (86, 204, 124)
DARK = (10, 18, 14, 232)
WHITE = (235, 245, 238)
RED = (255, 92, 72)


def font(size: int) -> ImageFont.FreeTypeFont:
    return ImageFont.truetype(str(FONT), size)


def main() -> None:
    with urlopen(BASE_URL, timeout=30) as response:
        base = Image.open(BytesIO(response.read())).convert("RGB")
    base = base.resize((1600, 900), Image.LANCZOS).convert("RGBA")

    map_image = Image.open(MAP).convert("RGB").resize((372, 196), Image.LANCZOS)
    panel = (1150, 28, 1572, 330)

    shade = Image.new("RGBA", base.size, (0, 0, 0, 0))
    sd = ImageDraw.Draw(shade)
    sd.rounded_rectangle(panel, radius=14, fill=DARK, outline=GREEN, width=3)
    base = Image.alpha_composite(base, shade)

    px, py = panel[0] + 16, panel[1] + 14
    base.paste(map_image, (px, py + 44))
    d = ImageDraw.Draw(base)
    d.rectangle((px - 1, py + 43, px + 374, py + 241), outline=GREEN, width=2)

    marker = (px + 205, py + 132)
    d.ellipse(
        (marker[0] - 9, marker[1] - 9, marker[0] + 9, marker[1] + 9),
        outline=RED,
        width=4,
    )
    d.line((marker[0], marker[1], marker[0] + 38, marker[1] - 30), fill=RED, width=4)

    d.text((px, py), "GREENFIELD  /  SNOWRUNNER MINIMAP", font=font(18), fill=GREEN)
    d.text((px, py + 248), "LEVEL  level_us_01_01    2048 × 2048", font=font(17), fill=WHITE)
    d.text((px, py + 273), "TRUCK  X -128.4   Z 406.2   COURSE 327°", font=font(17), fill=(180, 220, 190))
    d.text((px, py + 296), "Ё / ~ / F9 toggle    + / - zoom", font=font(15), fill=GREEN)

    OUT.parent.mkdir(parents=True, exist_ok=True)
    base.convert("RGB").save(OUT, quality=92)
    print(OUT)


if __name__ == "__main__":
    main()
