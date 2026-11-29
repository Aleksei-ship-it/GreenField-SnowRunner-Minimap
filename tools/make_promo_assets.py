"""Generate promo/dashboard preview images from the bundled level map.

These are illustrative previews, not gameplay screenshots.
"""

from __future__ import annotations

from pathlib import Path

from PIL import Image, ImageDraw, ImageFont, ImageFilter

ROOT = Path(__file__).resolve().parents[1]
MAP = ROOT / "assets" / "SnowLoader" / "maps" / "level_us_01_01.jpg"
FONT = ROOT / "assets" / "SnowLoader" / "DejaVuSans.ttf"
OUT = ROOT / "assets" / "screenshots"
OUT.mkdir(parents=True, exist_ok=True)

GREEN = (86, 204, 124)
DARK = (10, 18, 14, 235)
WHITE = (235, 245, 238)


def font(size: int):
    return ImageFont.truetype(str(FONT), size)


def base_map(size: tuple[int, int], crop_scale: float = 1.0) -> Image.Image:
    image = Image.open(MAP).convert("RGB")
    if crop_scale != 1.0:
        w, h = image.size
        nw, nh = int(w * crop_scale), int(h * crop_scale)
        left, top = (w - nw) // 2, (h - nh) // 2
        image = image.crop((left, top, left + nw, top + nh))
    return image.resize(size, Image.LANCZOS)


def overlay_panel(draw: ImageDraw.ImageDraw, x: int, y: int, w: int, h: int) -> None:
    draw.rounded_rectangle((x, y, x + w, y + h), radius=16, fill=DARK, outline=GREEN, width=2)


def banner() -> None:
    img = base_map((1200, 630), crop_scale=0.72).convert("RGBA")
    veil = Image.new("RGBA", img.size, (4, 12, 8, 150))
    img = Image.alpha_composite(img, veil)
    d = ImageDraw.Draw(img)
    overlay_overlay = Image.new("RGBA", img.size, (0, 0, 0, 0))
    od = ImageDraw.Draw(overlay_overlay)
    od.rounded_rectangle((60, 90, 1140, 540), radius=24, fill=(8, 20, 14, 220), outline=GREEN, width=3)
    img = Image.alpha_composite(img, overlay_overlay)
    d = ImageDraw.Draw(img)
    d.text((100, 140), "GreenField", font=font(34), fill=GREEN)
    d.text((100, 190), "SnowRunner Minimap", font=font(68), fill=WHITE)
    d.text((100, 300), "Full level map • exact coordinates • movement-based heading", font=font(28), fill=WHITE)
    d.text((100, 360), "Offline. Single-player. No DLL proxying.", font=font(24), fill=(170, 205, 180))
    d.text((100, 430), "F9 / ~ to toggle    + / - to zoom", font=font(26), fill=GREEN)
    img.convert("RGB").save(OUT / "banner.png", quality=92)


def dashboard(full: bool) -> None:
    size = (1600, 900)
    img = base_map(size, crop_scale=1.0 if full else 0.46).convert("RGBA")
    d = ImageDraw.Draw(img)

    if full:
        # Whole-level frame with a small truck marker.
        marker = (800, 450)
        d.ellipse((marker[0] - 18, marker[1] - 18, marker[0] + 18, marker[1] + 18), outline=(255, 92, 72), width=6)
        d.line((marker[0], marker[1], marker[0] + 110, marker[1] - 70), fill=(255, 92, 72), width=7)
        d.text((marker[0] + 28, marker[1] - 110), "TRUCK  -128, 406  •  heading 327°", font=font(22), fill=WHITE, stroke_width=2, stroke_fill=(0, 0, 0))
        panel = (40, 40, 560, 210)
    else:
        # Zoomed view with the map following the truck.
        marker = (800, 450)
        d.ellipse((marker[0] - 20, marker[1] - 20, marker[0] + 20, marker[1] + 20), outline=(255, 92, 72), width=7)
        d.line((marker[0], marker[1], marker[0] - 90, marker[1] - 110), fill=(255, 92, 72), width=7)
        d.text((marker[0] + 30, marker[1] - 120), "TRUCK  -128, 406  •  heading 327°", font=font(22), fill=WHITE, stroke_width=2, stroke_fill=(0, 0, 0))
        panel = (40, 40, 620, 240)

    overlay = Image.new("RGBA", img.size, (0, 0, 0, 0))
    od = ImageDraw.Draw(overlay)
    od.rounded_rectangle(panel, radius=16, fill=DARK, outline=GREEN, width=2)
    img = Image.alpha_composite(img, overlay)
    d = ImageDraw.Draw(img)
    x, y = panel[0] + 24, panel[1] + 20
    d.text((x, y), "GREENFIELD • SNOWRUNNER MINIMAP", font=font(24), fill=GREEN)
    d.text((x, y + 44), "LEVEL  level_us_01_01   •   2048 × 2048", font=font(26), fill=WHITE)
    d.text((x, y + 88), "MODE   " + ("FULL MAP" if full else "FOLLOW TRUCK"), font=font(26), fill=WHITE)
    d.text((x, y + 132), "TRUCK  X -128.4   Z  406.2   •   COURSE 327°", font=font(24), fill=(180, 220, 190))
    if not full:
        d.text((x, y + 172), "ZOOM  4.0×   •   + / - to change", font=font(22), fill=(180, 220, 190))

    d.rounded_rectangle((size[0] - 330, size[1] - 92, size[0] - 30, size[1] - 30), radius=14, fill=(8, 20, 14, 210), outline=GREEN, width=2)
    d.text((size[0] - 305, size[1] - 72), "Ё / ~ / F9  toggle     + / -  zoom", font=font(20), fill=WHITE)

    name = "dashboard-full.png" if full else "dashboard-zoom.png"
    img.convert("RGB").save(OUT / name, quality=92)


if __name__ == "__main__":
    banner()
    dashboard(full=True)
    dashboard(full=False)
    print("generated:", ", ".join(p.name for p in sorted(OUT.glob("*.png"))))
