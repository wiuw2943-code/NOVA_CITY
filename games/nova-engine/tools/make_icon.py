#!/usr/bin/env python3
"""NOVA CITY launcher icon generator (0.8) - Vice City STYLE homage, 100% original
procedural art (neon sunset, scanline sun, palm silhouettes, skyline, sports car,
chrome-gradient title). No Rockstar artwork/text/logo is used or copied; the title
is our own game name "NOVA CITY"."""
import math, os, random
from PIL import Image, ImageDraw, ImageFilter, ImageFont

S = 1024  # supersample canvas, downscaled to targets
FONT_BI = "/usr/share/fonts/truetype/liberation/LiberationSans-BoldItalic.ttf"
FONT_B  = "/usr/share/fonts/truetype/liberation/LiberationSans-Bold.ttf"

def lerp(a, b, t): return tuple(int(a[i] + (b[i]-a[i])*t) for i in range(3))

def vgrad(w, h, stops):
    img = Image.new("RGB", (w, h))
    d = ImageDraw.Draw(img)
    for y in range(h):
        t = y / max(1, h-1)
        for i in range(len(stops)-1):
            t0, c0 = stops[i]; t1, c1 = stops[i+1]
            if t0 <= t <= t1:
                d.line([(0, y), (w, y)], fill=lerp(c0, c1, (t-t0)/max(1e-6, t1-t0)))
                break
    return img

SKY_STOPS = [(0.0,(43,16,85)), (0.35,(120,30,110)), (0.55,(255,46,136)),
             (0.72,(255,110,64)), (0.85,(255,170,80)), (1.0,(255,209,102))]

def draw_sky(img, with_sun=True):
    d = ImageDraw.Draw(img, "RGBA")
    W, H = img.size
    horizon = int(H*0.78)
    # stars in upper sky
    rnd = random.Random(7)
    for _ in range(90):
        x, y = rnd.uniform(0, W), rnd.uniform(0, H*0.4)
        r = rnd.uniform(0.8, 2.2); a = rnd.randint(60, 200)
        d.ellipse([x-r, y-r, x+r, y+r], fill=(255,255,255,a))
    if with_sun:
        cx, cy, R = W*0.5, H*0.55, W*0.30
        # glow
        glow = Image.new("RGBA", (W, H), (0,0,0,0))
        gd = ImageDraw.Draw(glow)
        gd.ellipse([cx-R*1.5, cy-R*1.5, cx+R*1.5, cy+R*1.5], fill=(255,120,160,90))
        img.paste(Image.alpha_composite(img.convert("RGBA"), glow.filter(ImageFilter.GaussianBlur(60))).convert("RGB"), (0,0))
        d = ImageDraw.Draw(img, "RGBA")
        # sun disc with vertical gradient (gold top -> pink bottom)
        sun = Image.new("RGBA", (W, H), (0,0,0,0))
        sd = ImageDraw.Draw(sun)
        for yy in range(int(cy-R), int(cy+R)):
            t = (yy-(cy-R))/(2*R)
            col = lerp((255,230,140), (255,46,136), max(0.0, min(1.0, t)))
            half = math.sqrt(max(0.0, R*R-(yy-cy)**2))
            sd.line([(cx-half, yy), (cx+half, yy)], fill=col+(255,))
        # scanline cuts in lower half (gaps grow downward)
        gap = 3; yy = cy + R*0.02
        while yy < cy + R:
            sd.rectangle([cx-R, yy, cx+R, yy+gap], fill=(0,0,0,0))
            yy += gap + 14; gap += 3
        img.paste(sun, (0,0), sun)
        d = ImageDraw.Draw(img, "RGBA")
    return horizon

def draw_skyline(d, W, horizon, color, seed, hmin, hmax, windows=True):
    rnd = random.Random(seed)
    x = -10
    while x < W+10:
        bw = rnd.randint(int(W*0.05), int(W*0.12))
        bh = rnd.randint(int(horizon*hmin), int(horizon*hmax))
        d.rectangle([x, horizon-bh, x+bw, horizon], fill=color)
        if rnd.random() < 0.35:
            d.rectangle([x+bw//2-3, horizon-bh-18, x+bw//2+3, horizon-bh], fill=color)
        if windows:
            for wy in range(horizon-bh+10, horizon-12, 22):
                for wx in range(x+8, x+bw-10, 18):
                    if rnd.random() < 0.4:
                        wc = rnd.choice([(255,220,120,230),(140,240,255,230),(255,140,200,230)])
                        d.rectangle([wx, wy, wx+8, wy+11], fill=wc)
        x += bw + rnd.randint(4, 16)

def draw_palm(d, x, base_y, h, lean=1):
    # trunk: tapered segments along a quadratic curve
    top_x, top_y = x + lean*h*0.16, base_y - h
    steps = 14
    for i in range(steps):
        t0, t1 = i/steps, (i+1)/steps
        def pt(t):
            bx = (1-t)**2*x + 2*(1-t)*t*(x+lean*h*0.02) + t*t*top_x
            by = (1-t)**2*base_y + 2*(1-t)*t*(base_y-h*0.55) + t*t*top_y
            return bx, by
        wdt = max(2, int(h*0.035*(1-t0*0.6)))
        d.line([pt(t0), pt(t1)], fill=(8,6,16,255), width=wdt)
    # fronds
    for k in range(7):
        ang = math.radians(-170 + k*28)  # fan upward/outward
        L = h*0.5
        ex, ey = top_x + math.cos(ang)*L, top_y + math.sin(ang)*L*0.55
        mx, my = top_x + math.cos(ang)*L*0.55, top_y + math.sin(ang)*L*0.55 - h*0.14
        pts = []
        for i in range(11):
            t = i/10
            px = (1-t)**2*top_x + 2*(1-t)*t*mx + t*t*ex
            py = (1-t)**2*top_y + 2*(1-t)*t*my + t*t*ey + t*t*h*0.12
            pts.append((px, py))
        d.line(pts, fill=(8,6,16,255), width=max(2, int(h*0.018)))
    # coconuts
    d.ellipse([top_x-9, top_y-2, top_x+9, top_y+16], fill=(8,6,16,255))

def draw_car(img, cx, cy, w):
    """Sleek sports-car silhouette, side view, neon underglow. cy = ground line."""
    h = w*0.30
    # underglow
    glow = Image.new("RGBA", img.size, (0,0,0,0))
    gd = ImageDraw.Draw(glow)
    gd.ellipse([cx-w*0.55, cy-h*0.10, cx+w*0.55, cy+h*0.16], fill=(255,46,136,150))
    comp = Image.alpha_composite(img.convert("RGBA"), glow.filter(ImageFilter.GaussianBlur(18)))
    img.paste(comp if img.mode == "RGBA" else comp.convert("RGB"), (0,0))
    d = ImageDraw.Draw(img, "RGBA")
    body = [(cx-w*0.50, cy-h*0.28), (cx-w*0.47, cy-h*0.52), (cx-w*0.30, cy-h*0.60),
            (cx-w*0.16, cy-h*0.92), (cx+w*0.10, cy-h*0.98), (cx+w*0.24, cy-h*0.62),
            (cx+w*0.42, cy-h*0.55), (cx+w*0.50, cy-h*0.40), (cx+w*0.50, cy-h*0.26),
            (cx+w*0.34, cy-h*0.24), (cx+w*0.30, cy-h*0.06), (cx+w*0.16, cy-h*0.06),
            (cx+w*0.12, cy-h*0.24), (cx-w*0.18, cy-h*0.24), (cx-w*0.22, cy-h*0.06),
            (cx-w*0.36, cy-h*0.06), (cx-w*0.40, cy-h*0.24)]
    d.polygon(body, fill=(10,8,22,255))
    # cabin glass
    d.polygon([(cx-w*0.11, cy-h*0.84), (cx+w*0.06, cy-h*0.87), (cx+w*0.16, cy-h*0.65), (cx-w*0.02, cy-h*0.64)],
              fill=(0,150,190,190))
    # neon side stripe
    d.line([(cx-w*0.46, cy-h*0.36), (cx+w*0.46, cy-h*0.36)], fill=(0,229,255,255), width=max(2, int(w*0.012)))
    # spoiler
    d.polygon([(cx-w*0.52, cy-h*0.72), (cx-w*0.38, cy-h*0.72), (cx-w*0.40, cy-h*0.60), (cx-w*0.50, cy-h*0.60)], fill=(10,8,22,255))
    # wheels with neon rims
    for wx in (cx-w*0.29, cx+w*0.23):
        r = h*0.20
        d.ellipse([wx-r, cy-r*2+h*0.02, wx+r, cy+h*0.02], fill=(5,4,12,255))
        d.ellipse([wx-r*0.55, cy-r*1.55+h*0.02, wx+r*0.55, cy-r*0.45+h*0.02], outline=(255,46,136,255), width=max(2, int(w*0.01)))
    # headlight + taillight
    d.ellipse([cx+w*0.44, cy-h*0.48, cx+w*0.50, cy-h*0.40], fill=(255,240,180,255))
    d.rectangle([cx-w*0.50, cy-h*0.46, cx-w*0.44, cy-h*0.40], fill=(255,60,60,255))

def chrome_text(base, text, cx, cy, size):
    """Draw bold-italic text with chrome gradient fill, navy outline, neon glow."""
    font = ImageFont.truetype(FONT_BI, size)
    tmp = Image.new("RGBA", base.size, (0,0,0,0))
    td = ImageDraw.Draw(tmp)
    bbox = td.textbbox((0,0), text, font=font, stroke_width=max(2, size//14))
    tw, th = bbox[2]-bbox[0], bbox[3]-bbox[1]
    x, y = cx-tw/2-bbox[0], cy-th/2-bbox[1]
    # glow layer (pink + cyan offset)
    glow = Image.new("RGBA", base.size, (0,0,0,0))
    gd = ImageDraw.Draw(glow)
    gd.text((x, y), text, font=font, fill=(255,46,136,200), stroke_width=max(3, size//10), stroke_fill=(255,46,136,200))
    base.paste(Image.alpha_composite(base.convert("RGBA"), glow.filter(ImageFilter.GaussianBlur(size//7))).convert("RGB"), (0,0))
    # gradient-filled text via mask
    mask = Image.new("L", base.size, 0)
    md = ImageDraw.Draw(mask)
    md.text((x, y), text, font=font, fill=255)
    grad = vgrad(base.size[0], base.size[1],
                 [(0.0,(255,255,255)), (0.38,(170,240,255)), (0.52,(40,120,255)),
                  (0.58,(255,46,136)), (0.72,(255,150,90)), (1.0,(255,220,150))])
    # restrict gradient to text band
    band = Image.new("RGBA", base.size, (0,0,0,0))
    band.paste(grad, (0,0))
    band.putalpha(mask)
    out = base.convert("RGBA")
    # outline first (draw text in navy with big stroke on out)
    od = ImageDraw.Draw(out)
    od.text((x, y), text, font=font, fill=(10,10,40,255), stroke_width=max(3, size//11), stroke_fill=(10,10,40,255))
    out.alpha_composite(band)
    # top highlight line
    hl = Image.new("RGBA", base.size, (0,0,0,0))
    hd = ImageDraw.Draw(hl)
    hd.text((x, y-size*0.03), text, font=font, fill=(255,255,255,90))
    hl.putalpha(Image.composite(hl.split()[3], Image.new("L", base.size, 0), mask))
    out.alpha_composite(hl)
    base.paste(out.convert("RGB"), (0,0))

def make_full():
    img = vgrad(S, S, SKY_STOPS)
    horizon = draw_sky(img)
    d = ImageDraw.Draw(img, "RGBA")
    # ocean / ground
    d.rectangle([0, horizon, S, S], fill=(16,10,34,255))
    # neon reflection streaks on ground
    rnd = random.Random(3)
    for i in range(46):
        yy = horizon + 8 + i*(S-horizon-16)/46
        ln = rnd.uniform(S*0.05, S*0.3); xx = rnd.uniform(0, S-ln)
        col = rnd.choice([(255,46,136,110),(0,229,255,100),(255,170,80,110)])
        d.line([(xx, yy), (xx+ln, yy)], fill=col, width=3)
    draw_skyline(d, S, horizon, (38,20,70,255), 11, 0.30, 0.62, windows=False)
    draw_skyline(d, S, horizon, (12,8,26,255), 23, 0.18, 0.5, windows=True)
    draw_palm(d, S*0.10, S*0.94, S*0.42, lean=1)
    draw_palm(d, S*0.90, S*0.94, S*0.36, lean=-1)
    draw_palm(d, S*0.80, S*0.94, S*0.26, lean=-1)
    draw_car(img, S*0.5, S*0.93, S*0.62)
    chrome_text(img, "NOVA", S*0.5, S*0.16, int(S*0.17))
    chrome_text(img, "CITY", S*0.5, S*0.305, int(S*0.17))
    return img

def make_adaptive_bg():
    img = vgrad(S, S, SKY_STOPS)
    horizon = draw_sky(img)
    d = ImageDraw.Draw(img, "RGBA")
    d.rectangle([0, horizon, S, S], fill=(16,10,34,255))
    return img

def make_adaptive_fg():
    img = Image.new("RGBA", (S, S), (0,0,0,0))
    d = ImageDraw.Draw(img, "RGBA")
    horizon = int(S*0.78)
    draw_skyline(d, S, horizon, (12,8,26,255), 23, 0.18, 0.5, windows=True)
    draw_palm(d, S*0.14, S*0.92, S*0.38, lean=1)
    draw_palm(d, S*0.86, S*0.92, S*0.32, lean=-1)
    draw_car(img, S*0.5, S*0.91, S*0.56)
    # title on transparent: draw onto temp then paste with alpha
    tmp = Image.new("RGB", (S, S), (0,0,0))
    chrome_text(tmp, "NOVA", S*0.5, S*0.20, int(S*0.15))
    chrome_text(tmp, "CITY", S*0.5, S*0.33, int(S*0.15))
    # use luminance as alpha for the text block region (top 45%)
    gray = tmp.convert("L").point(lambda v: 255 if v > 25 else 0)
    region = Image.new("L", (S, S), 0)
    region.paste(gray.crop((0, 0, S, int(S*0.45))), (0, 0))
    img.paste(tmp, (0, 0), region)
    return img

def save(img, path, size):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    img.resize((size, size), Image.LANCZOS).save(path)
    print("wrote", path, size)

if __name__ == "__main__":
    res = os.path.expanduser("~/workspace/nova_engine/app/src/main/res")
    full = make_full()
    save(full, os.path.expanduser("~/workspace/your_files/NOVA_CITY_icon_512.png"), 512)
    for name, px in [("mdpi",48),("hdpi",72),("xhdpi",96),("xxhdpi",144),("xxxhdpi",192)]:
        save(full, f"{res}/mipmap-{name}/ic_launcher.png", px)
        # round: circular mask
        r = full.resize((px, px), Image.LANCZOS).convert("RGBA")
        m = Image.new("L", (px, px), 0)
        ImageDraw.Draw(m).ellipse([0, 0, px, px], fill=255)
        r.putalpha(m)
        save(r, f"{res}/mipmap-{name}/ic_launcher_round.png", px)
    bg = make_adaptive_bg(); fg = make_adaptive_fg()
    save(bg, f"{res}/mipmap-xxxhdpi/ic_launcher_background.png", 432)
    save(fg, f"{res}/mipmap-xxxhdpi/ic_launcher_foreground.png", 432)
    print("done")
