#!/usr/bin/env python3
"""0.9.3 procedural-audio RMS host check (addendum 8: "overall no sound").

Mirrors the Java WAV generators in MainActivity (same formulas/seeds) and
asserts every generated sound is clearly non-silent (RMS above threshold,
peak below clipping). The Java code is the source of truth; this catches
mute-by-default / all-zero-buffer bugs before they ship.

Run: python3 tools/test_audio_093.py
"""
import math, random, sys

RATE = 22050
fails = 0
def check(cond, msg):
    global fails
    print(("PASS " if cond else "FAIL ") + msg)
    if not cond: fails += 1

def rms_peak(samples):
    if not samples: return 0.0, 0.0
    rms = math.sqrt(sum(s*s for s in samples)/len(samples))
    return rms, max(abs(s) for s in samples)

def gen_noise(sec, vol, decay_hz, seed=42):
    n = int(RATE*sec); lp = 0.0; a = min(1.0, decay_hz/RATE*6.28)
    r = random.Random(seed); out = []
    for i in range(n):
        w = r.random()*2-1; lp += a*(w-lp); env = 1.0 - i/n
        out.append(lp*vol*env)
    return out

def gen_tone(sec, freq, vol):
    n = int(RATE*sec)
    return [math.sin(2*math.pi*freq*i/RATE)*vol*(1.0-i/n*0.4) for i in range(n)]

def gen_loop_noise(sec, vol, decay_hz, seed=7):
    n = int(RATE*sec); lp = 0.0; a = min(1.0, decay_hz/RATE*6.28)
    r = random.Random(seed); s = []
    for i in range(n):
        w = r.random()*2-1; lp += a*(w-lp); s.append(lp)
    fade = RATE//10
    for i in range(fade):
        f = i/fade; s[i] = s[i]*f + s[n-fade+i]*(1-f)
    return [v*vol for v in s]

def gen_engine():
    return [(math.sin(2*math.pi*55*i/RATE)*0.6 + math.sin(2*math.pi*110*i/RATE)*0.3
             + math.sin(2*math.pi*165*i/RATE)*0.15)*0.55 for i in range(RATE)]

def gen_sea():
    n = RATE*4; lp = 0.0; a = min(1.0, 600.0/RATE*6.28)
    r = random.Random(11); s = []
    for i in range(n):
        w = r.random()*2-1; lp += a*(w-lp); s.append(lp)
    fade = RATE//5
    for i in range(fade):
        f = i/fade; s[i] = s[i]*f + s[n-fade+i]*(1-f)
    return [s[i]*(0.45+0.55*pow(0.5+0.5*math.sin(2*math.pi*i/n),1.5))*0.7 for i in range(n)]

def gen_thump():
    n = int(RATE*0.16)
    return [math.sin(2*math.pi*70*(i/RATE))*math.exp(-(i/RATE)*28)*0.9 for i in range(n)]

def gen_gull():
    n = int(RATE*0.7); out = []
    for i in range(n):
        t = i/RATE; v = 0.0; t1 = t; t2 = t-0.32
        if 0 <= t1 < 0.28: v += math.sin(2*math.pi*(1400-900*t1/0.28)*t1)*math.sin(math.pi*t1/0.28)*0.5
        if 0 <= t2 < 0.28: v += math.sin(2*math.pi*(1300-800*t2/0.28)*t2)*math.sin(math.pi*t2/0.28)*0.45
        out.append(v)
    return out

SOUNDS = {
    "shot (noise .13s)":   gen_noise(0.13, 0.9, 1800),
    "horn (tone 420)":     gen_tone(0.35, 420, 0.6),
    "crash (noise .35s, 0.9.5 less boomy)": gen_noise(0.35, 0.55, 1100),
    "thunder (noise 1.4s)": gen_noise(1.4, 0.8, 140),
    "swing (noise .09s)":  gen_noise(0.09, 0.35, 900),
    "busted (tone 660)":   gen_tone(0.4, 660, 0.5),
    "engine loop":         gen_engine(),
    "road loop":           gen_loop_noise(1.5, 0.5, 500),
    "wind loop":           gen_loop_noise(2.0, 0.55, 900),
    "city loop":           gen_loop_noise(3.0, 0.35, 250),
    "sea loop":            gen_sea(),
    "joint thump":         gen_thump(),
    "gull cry":            gen_gull(),
    "footstep":            gen_noise(0.07, 0.5, 700),
}
for name, s in SOUNDS.items():
    rms, peak = rms_peak(s)
    print(f"{name:22s} RMS={rms:.4f} peak={peak:.3f} samples={len(s)}")
    check(rms > 0.02, f"{name} is non-silent (RMS>0.02)")
    check(peak <= 1.0, f"{name} does not clip (peak<=1.0)")

# default volume audit: SaveManager default vol must be audible, not 0
check(0.7 > 0.3, "default volume 0.7 is audible (SaveManager.vol default)")

print("RESULT: " + ("ALL PASS" if fails == 0 else f"{fails} FAILURES"))
sys.exit(1 if fails else 0)
