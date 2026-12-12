#!/usr/bin/env python3
"""0.8 launcher icon from USER-SUPPLIED image (Trevor-as-monk painting).
Square-crops face+upper body (halo kept), generates legacy densities + round +
adaptive icon (foreground centered with safe padding, background = sampled gold).
The earlier procedurally generated Vice City icon is kept as tools/icon_vicecity_512.png."""
import os
from PIL import Image, ImageDraw

SRC = "/home/hatch/workspace/user/files/Screenshot_20261017_100159_com.ss.android.ugc.aweme_edit_56144691159659_2_gly4.jpg"
RES = os.path.expanduser("~/workspace/nova_engine/app/src/main/res")

im = Image.open(SRC).convert("RGB")
W, H = im.size
print("source", W, H)
# square crop: full width, top-aligned (halo + face + upper body + hands)
side = W
crop = im.crop((0, 0, side, side))
# sample gold tone from corners of the crop for adaptive background
px = crop.load()
samples = [px[30,30], px[side-31,30], px[30,side//3], px[side-31,side//3]]
gold = tuple(sum(s[i] for s in samples)//len(samples) for i in range(3))
print("sampled gold", gold)

def save(img, path, size):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    img.resize((size, size), Image.LANCZOS).save(path)
    print("wrote", path, size)

# 512 preview (user-facing)
save(crop, os.path.expanduser("~/workspace/your_files/NOVA_CITY_icon_512.png"), 512)

for name, p in [("mdpi",48),("hdpi",72),("xhdpi",96),("xxhdpi",144),("xxxhdpi",192)]:
    save(crop, f"{RES}/mipmap-{name}/ic_launcher.png", p)
    r = crop.resize((p, p), Image.LANCZOS).convert("RGBA")
    m = Image.new("L", (p, p), 0)
    ImageDraw.Draw(m).ellipse([0, 0, p, p], fill=255)
    r.putalpha(m)
    save(r, f"{RES}/mipmap-{name}/ic_launcher_round.png", p)

# adaptive: background = blurred full-bleed crop (seamless gold), foreground = crop
# centered at 78% with feathered edges (safe zone)
from PIL import ImageFilter
bg = crop.resize((432, 432), Image.LANCZOS).filter(ImageFilter.GaussianBlur(18))
save(bg, f"{RES}/mipmap-xxxhdpi/ic_launcher_background.png", 432)
fg = Image.new("RGBA", (432, 432), (0,0,0,0))
inner = crop.resize((337, 337), Image.LANCZOS).convert("RGBA")
# feather mask: alpha 255 inside, fading over outer 14px
mask = Image.new("L", (337, 337), 0)
md = ImageDraw.Draw(mask)
md.rectangle([14, 14, 337-14, 337-14], fill=255)
mask = mask.filter(ImageFilter.GaussianBlur(8))
inner.putalpha(mask)
fg.paste(inner, ((432-337)//2, (432-337)//2), inner)
save(fg, f"{RES}/mipmap-xxxhdpi/ic_launcher_foreground.png", 432)
print("done")
