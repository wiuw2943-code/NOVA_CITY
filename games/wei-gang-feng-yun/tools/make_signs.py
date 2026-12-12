#!/usr/bin/env python3
"""
Generate Chinese neon sign textures for NOVA ENGINE 0.9.0 as a C++ header.

Renders 8 signs, each 256x64 RGBA, dark background with bright neon-style
text (different colour per sign), and emits:

    app/src/main/cpp/engine/Signs.h

    #pragma once
    namespace nova {
      static const int SIGN_W=256, SIGN_H=64, SIGN_COUNT=8;
      static const unsigned char SIGN_DATA[SIGN_COUNT][SIGN_W*SIGN_H*4] = { {...}, ... };
    }

Data layout: row-major RGBA bytes. Each image is flipped vertically before
emitting bytes, because glTexImage2D row 0 corresponds to v=0 (bottom)
while PIL row 0 is the top. With the engine's cube UVs -- (0,0) at
(-.5,-.5) bottom-left, (0,1) top-left -- the flipped data makes the text
read correctly when sampled with standard quad UVs.

Requires: Python 3 + PIL (Pillow).
Font: /usr/share/fonts/opentype/noto/NotoSerifCJK-Bold.ttc if it loads,
otherwise the first CJK font found via `fc-list :lang=zh`.

Usage:
    python3 tools/make_signs.py [output_path]
"""

import subprocess
import sys
from pathlib import Path

from PIL import Image, ImageDraw, ImageFilter, ImageFont

SIGN_W = 256
SIGN_H = 64

PREFERRED_FONT = "/usr/share/fonts/opentype/noto/NotoSerifCJK-Bold.ttc"

# (text, neon RGB) -- index order is part of the engine-facing contract.
SIGNS = [
    ("茶餐廳", (255, 80, 190)),   # 0 pink
    ("藥房", (0, 230, 255)),      # 1 cyan
    ("金舖", (255, 195, 40)),     # 2 gold
    ("電器行", (255, 130, 20)),   # 3 orange
    ("便利店", (60, 255, 110)),   # 4 green
    ("五金店", (170, 215, 255)),  # 5 white-blue
    ("腸粉店", (255, 70, 110)),   # 6 red-pink
    ("地鐵站", (255, 45, 45)),    # 7 red (with white-hot core)
    ("大押", (255, 60, 60)),      # 8 classic HK pawnshop neon (red)
    ("酒樓", (255, 170, 60)),     # 9 restaurant gold
    ("涼茶", (80, 230, 140)),     # 10 herbal tea green
    ("找換店", (120, 200, 255)),  # 11 money changer blue
    ("時鐘酒店", (255, 110, 200)),# 12 hourly hotel pink
    ("雲吞麵", (255, 210, 90)),   # 13 wonton noodles
    ("燒臘", (255, 90, 50)),      # 14 roast meat
    ("押店", (255, 80, 80)),      # 15 pawnshop alt
    ("槍店", (255, 60, 60)),      # 16 gun shop (story round, replaces 五金店 board)
    ("軍品店", (140, 220, 140)),  # 17 militaria shop (story round)
    ("機場", (120, 200, 255)),    # 18 airport (map-completion round, island SE)
    ("商場", (255, 150, 220)),    # 19 shopping mall (map-completion round)
    ("大學", (140, 255, 190)),    # 20 university (map-completion round)
]

BG = (8, 8, 16, 255)  # near-black blue-tinted background


def find_font_path() -> str:
    """Return a loadable CJK font path: preferred first, then fc-list."""
    candidates = [PREFERRED_FONT]
    try:
        out = subprocess.run(
            ["fc-list", ":lang=zh", "file"],
            capture_output=True, text=True, timeout=15,
        ).stdout
        for line in out.splitlines():
            path = line.split(":")[0].strip()
            if path:
                candidates.append(path)
    except Exception:
        pass
    for path in candidates:
        try:
            ImageFont.truetype(path, 24)
            return path
        except Exception:
            continue
    raise RuntimeError("no loadable CJK font found (tried preferred path and fc-list :lang=zh)")


def fit_font(font_path: str, text: str, max_w: int, max_h: int) -> ImageFont.FreeTypeFont:
    """Largest font size whose rendered text fits inside max_w x max_h."""
    lo, hi, best = 8, 72, None
    while lo <= hi:
        mid = (lo + hi) // 2
        font = ImageFont.truetype(font_path, mid)
        bbox = font.getbbox(text)
        w, h = bbox[2] - bbox[0], bbox[3] - bbox[1]
        if w <= max_w and h <= max_h:
            best = font
            lo = mid + 1
        else:
            hi = mid - 1
    if best is None:
        best = ImageFont.truetype(font_path, 8)
    return best


def tint(mask: Image.Image, rgb) -> Image.Image:
    """Colourise a grayscale mask into an RGBA layer with rgb colour."""
    layer = Image.new("RGBA", mask.size, (rgb[0], rgb[1], rgb[2], 0))
    layer.putalpha(mask)
    return layer


def mix(rgb, other, t: float):
    return tuple(int(round(a + (b - a) * t)) for a, b in zip(rgb, other))


def render_sign(font_path: str, text: str, neon) -> Image.Image:
    """Render one 256x64 RGBA neon sign (not yet flipped)."""
    img = Image.new("RGBA", (SIGN_W, SIGN_H), BG)
    draw = ImageDraw.Draw(img)

    # Faint border in a dimmed neon colour, like a sign board edge.
    dim = mix(neon, (0, 0, 0), 0.55)
    draw.rectangle([1, 1, SIGN_W - 2, SIGN_H - 2], outline=dim + (255,), width=2)

    font = fit_font(font_path, text, SIGN_W - 24, SIGN_H - 16)
    bbox = font.getbbox(text)
    tw, th = bbox[2] - bbox[0], bbox[3] - bbox[1]
    x = (SIGN_W - tw) // 2 - bbox[0]
    y = (SIGN_H - th) // 2 - bbox[1]

    # Text mask (white text on black).
    mask = Image.new("L", (SIGN_W, SIGN_H), 0)
    ImageDraw.Draw(mask).text((x, y), text, font=font, fill=255)

    # Neon layers, back to front:
    #  1. wide soft halo, 2. tight glow, 3. bright core, 4. white-hot centre.
    halo = mask.filter(ImageFilter.GaussianBlur(7))
    img.alpha_composite(tint(halo, mix(neon, (0, 0, 0), 0.25)))

    glow = mask.filter(ImageFilter.GaussianBlur(3))
    img.alpha_composite(tint(glow, neon))

    core = mix(neon, (255, 255, 255), 0.35)
    img.alpha_composite(tint(mask, core))

    # Shrink the mask to get a thin hot centre line (pure white for sign 7
    # reads as red/white; for others it is a near-white tint of the neon).
    hot_mask = mask.filter(ImageFilter.MinFilter(3))
    hot = (255, 255, 255) if neon == (255, 45, 45) else mix(neon, (255, 255, 255), 0.8)
    img.alpha_composite(tint(hot_mask, hot))

    return img


def emit_header(images, out_path: Path) -> None:
    lines = []
    lines.append("#pragma once")
    lines.append("// Generated by tools/make_signs.py -- do not edit by hand.")
    lines.append(f"// {len(images)} neon sign textures, 256x64 RGBA, row-major.")
    lines.append("// Each image is flipped vertically: glTexImage2D row 0 = v=0 (bottom),")
    lines.append("// so text reads correctly with standard quad UVs (0,0 bottom-left).")
    lines.append("namespace nova {")
    lines.append(f"static const int SIGN_W={SIGN_W}, SIGN_H={SIGN_H}, SIGN_COUNT={len(images)};")
    lines.append("static const unsigned char SIGN_DATA[SIGN_COUNT][SIGN_W*SIGN_H*4] = {")
    for idx, img in enumerate(images):
        data = img.tobytes()  # RGBA, row-major, already flipped by caller
        assert len(data) == SIGN_W * SIGN_H * 4, (idx, len(data))
        lines.append(f"{{ // sign {idx}: {SIGNS[idx][0]}")
        # 32 values per line, no spaces, to keep the header compact.
        for i in range(0, len(data), 32):
            chunk = ",".join(str(b) for b in data[i:i + 32])
            suffix = "," if i + 32 < len(data) else ""
            lines.append(chunk + suffix)
        lines.append("}," if idx < len(images) - 1 else "}")
    lines.append("};")
    lines.append("} // namespace nova")
    out_path.write_text("\n".join(lines) + "\n", encoding="utf-8")


def main() -> int:
    script_dir = Path(__file__).resolve().parent
    default_out = script_dir.parent / "app" / "src" / "main" / "cpp" / "engine" / "Signs.h"
    out_path = Path(sys.argv[1]).resolve() if len(sys.argv) > 1 else default_out

    font_path = find_font_path()
    print(f"font: {font_path}")

    images = []
    for text, neon in SIGNS:
        img = render_sign(font_path, text, neon)
        # Flip vertically: PIL row 0 is top; GL row 0 (v=0) is bottom.
        img = img.transpose(Image.FLIP_TOP_BOTTOM)
        assert img.size == (SIGN_W, SIGN_H) and img.mode == "RGBA"
        images.append(img)
        print(f"  rendered {text} neon={neon}")

    out_path.parent.mkdir(parents=True, exist_ok=True)
    emit_header(images, out_path)
    size = out_path.stat().st_size
    print(f"wrote {out_path} ({size} bytes, {size / 1024:.1f} KiB)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
