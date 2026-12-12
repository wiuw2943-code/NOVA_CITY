#!/usr/bin/env python3
"""CGTE 0.9.9: generate the ORIGINAL glTF test model (no downloaded assets).

Builds a stylised display rifle on a stand from boxes/cylinders, with a node
hierarchy (root -> stand / rifle -> parts), two materials (gunmetal with an
embedded PNG texture, wood), and writes:
  - app/src/main/assets/models/cgte_rifle.glb   (shipped in the APK)
  - tools/testdata/cgte_rifle.gltf + cgte_rifle.bin + gunmetal.png (host tests)
Run: python3 tools/make_gltf_test_model.py
"""
import json, math, os, struct
from PIL import Image, ImageDraw

ROOT = os.path.join(os.path.dirname(__file__), "..")

def box(cx, cy, cz, sx, sy, sz):
    """Axis-aligned box -> (positions, normals, uvs, indices)."""
    x0, x1 = cx - sx / 2, cx + sx / 2
    y0, y1 = cy - sy / 2, cy + sy / 2
    z0, z1 = cz - sz / 2, cz + sz / 2
    faces = [
        ((0, 0, 1), [(x0, y0, z1), (x1, y0, z1), (x1, y1, z1), (x0, y1, z1)]),
        ((0, 0, -1), [(x1, y0, z0), (x0, y0, z0), (x0, y1, z0), (x1, y1, z0)]),
        ((1, 0, 0), [(x1, y0, z1), (x1, y0, z0), (x1, y1, z0), (x1, y1, z1)]),
        ((-1, 0, 0), [(x0, y0, z0), (x0, y0, z1), (x0, y1, z1), (x0, y1, z0)]),
        ((0, 1, 0), [(x0, y1, z1), (x1, y1, z1), (x1, y1, z0), (x0, y1, z0)]),
        ((0, -1, 0), [(x0, y0, z0), (x1, y0, z0), (x1, y0, z1), (x0, y0, z1)]),
    ]
    pos, nrm, uv, idx = [], [], [], []
    for n, quad in faces:
        b = len(pos) // 3
        for (x, y, z) in quad:
            pos += [x, y, z]; nrm += list(n)
        uv += [0, 0, 1, 0, 1, 1, 0, 1]
        idx += [b, b + 1, b + 2, b, b + 2, b + 3]
    return pos, nrm, uv, idx

def cylinder(cx, cy, cz, r, length, axis="x", seg=14):
    """Cylinder along x/y/z -> (positions, normals, uvs, indices)."""
    pos, nrm, uv, idx = [], [], [], []
    def pt(a, t):
        c, s = math.cos(a) * r, math.sin(a) * r
        if axis == "x": return (cx + t, cy + c, cz + s), (0, math.cos(a), math.sin(a))
        if axis == "y": return (cx + c, cy + t, cz + s), (math.cos(a), 0, math.sin(a))
        return (cx + c, cy + s, cz + t), (math.cos(a), math.sin(a), 0)
    for i in range(seg):
        a0, a1 = i * 2 * math.pi / seg, (i + 1) * 2 * math.pi / seg
        b = len(pos) // 3
        for (a, t) in [(a0, -length / 2), (a1, -length / 2), (a1, length / 2), (a0, length / 2)]:
            p, n = pt(a, t); pos += list(p); nrm += list(n)
        uv += [i / seg, 0, (i + 1) / seg, 0, (i + 1) / seg, 1, i / seg, 1]
        idx += [b, b + 1, b + 2, b, b + 2, b + 3]
    # caps
    for t, flip in [(-length / 2, True), (length / 2, False)]:
        b = len(pos) // 3
        c, n = pt(0, t)
        ctr = (cx, cy, cz)
        if axis == "x": ctr = (cx + t, cy, cz); cn = (-1, 0, 0) if flip else (1, 0, 0)
        elif axis == "y": ctr = (cx, cy + t, cz); cn = (0, -1, 0) if flip else (0, 1, 0)
        else: ctr = (cx, cy, cz + t); cn = (0, 0, -1) if flip else (0, 0, 1)
        pos += list(ctr); nrm += list(cn); uv += [0.5, 0.5]
        ring = []
        for i in range(seg + 1):
            p, _ = pt(i * 2 * math.pi / seg, t)
            pos += list(p); nrm += list(cn); uv += [0.5, 0.5]; ring.append(b + 1 + i)
        for i in range(seg):
            if flip: idx += [b, ring[i + 1], ring[i]]
            else: idx += [b, ring[i], ring[i + 1]]
    return pos, nrm, uv, idx

def merge(parts):
    pos, nrm, uv, idx = [], [], [], []
    for p, n, u, ix in parts:
        b = len(pos) // 3
        pos += p; nrm += n; uv += u; idx += [i + b for i in ix]
    return pos, nrm, uv, idx

def make_texture(path):
    im = Image.new("RGB", (128, 128), (52, 56, 62))
    d = ImageDraw.Draw(im)
    for i in range(0, 128, 16):
        d.line([(0, i), (128, i)], fill=(70, 76, 84), width=2)
        d.line([(i, 0), (i, 128)], fill=(40, 44, 50), width=2)
    for x, y in [(20, 20), (90, 40), (50, 95), (105, 105)]:
        d.ellipse([x, y, x + 10, y + 10], fill=(120, 128, 138))
    im.save(path, "PNG")

# --- geometry: rifle parts (local space, rifle points +X, ~1.1 m long) ---
metal_parts = [
    box(0.0, 0.0, 0.0, 0.42, 0.09, 0.06),          # receiver
    cylinder(0.38, 0.01, 0.0, 0.018, 0.42, "x"),   # barrel
    cylinder(0.60, 0.01, 0.0, 0.026, 0.06, "x"),   # muzzle brake
    box(0.05, -0.10, 0.0, 0.07, 0.16, 0.045),      # magazine
    box(-0.02, 0.085, 0.0, 0.16, 0.03, 0.04),      # top rail
    cylinder(0.06, 0.13, 0.0, 0.022, 0.14, "x"),   # scope tube
    box(0.06, 0.10, 0.0, 0.05, 0.04, 0.05),        # scope mount
    box(0.30, -0.045, 0.0, 0.20, 0.05, 0.055),     # handguard
]
wood_parts = [
    box(-0.34, -0.01, 0.0, 0.28, 0.10, 0.05),      # stock
    box(-0.16, -0.09, 0.0, 0.06, 0.13, 0.045),     # grip
]
stand_parts = [
    box(0.0, 0.03, 0.0, 0.9, 0.06, 0.3),           # base
    box(-0.25, 0.28, 0.0, 0.06, 0.5, 0.06),        # posts
    box(0.25, 0.28, 0.0, 0.06, 0.5, 0.06),
    box(0.0, 0.52, 0.0, 0.7, 0.05, 0.1),           # cradle bar
]

tex_path = "/tmp/cgte_gunmetal.png"
make_texture(tex_path)
tex_bytes = open(tex_path, "rb").read()

def build(external):
    """Return (gltf_dict, bin_bytes, png_bytes_or_None)."""
    bin_data = bytearray()
    views, accessors = [], []
    def add_view(data, target=None):
        off = len(bin_data)
        bin_data.extend(data)
        while len(bin_data) % 4: bin_data.append(0)
        v = {"buffer": 0, "byteOffset": off, "byteLength": len(data)}
        if target: v["target"] = target
        views.append(v)
        return len(views) - 1
    def add_accessor(view, ctype, count, atype, mn=None, mx=None):
        a = {"bufferView": view, "componentType": ctype, "count": count, "type": atype}
        if mn is not None: a["min"] = mn; a["max"] = mx
        accessors.append(a)
        return len(accessors) - 1
    def prim_for(parts, material):
        pos, nrm, uv, idx = merge(parts)
        pv = add_view(struct.pack("<%df" % len(pos), *pos), 34962)
        nv = add_view(struct.pack("<%df" % len(nrm), *nrm), 34962)
        uvv = add_view(struct.pack("<%df" % len(uv), *uv), 34962)
        iv = add_view(struct.pack("<%dI" % len(idx), *idx), 34963)
        mn = [min(pos[i::3]) for i in range(3)]; mx = [max(pos[i::3]) for i in range(3)]
        return {"attributes": {
                    "POSITION": add_accessor(pv, 5126, len(pos) // 3, "VEC3", mn, mx),
                    "NORMAL": add_accessor(nv, 5126, len(nrm) // 3, "VEC3"),
                    "TEXCOORD_0": add_accessor(uvv, 5126, len(uv) // 2, "VEC2")},
                "indices": add_accessor(iv, 5125, len(idx), "SCALAR"),
                "material": material, "mode": 4}
    meshes = [
        {"name": "rifle_metal", "primitives": [prim_for(metal_parts, 0)]},
        {"name": "rifle_wood", "primitives": [prim_for(wood_parts, 1)]},
        {"name": "stand", "primitives": [prim_for(stand_parts, 2)]},
    ]
    if external:
        images = [{"name": "gunmetal", "uri": "gunmetal.png", "mimeType": "image/png"}]
    else:
        iv = add_view(tex_bytes)
        images = [{"name": "gunmetal", "bufferView": iv, "mimeType": "image/png"}]
    gltf = {
        "asset": {"version": "2.0", "generator": "CGTE make_gltf_test_model.py (original test model)"},
        "scene": 0,
        "scenes": [{"name": "Scene", "nodes": [0]}],
        "nodes": [
            {"name": "root", "children": [1, 2]},
            {"name": "stand", "mesh": 2},
            {"name": "rifle", "translation": [0.0, 0.62, 0.0], "rotation": [0.0, -0.12, 0.0, 0.9928],
             "children": [3, 4]},
            {"name": "rifle_metal", "mesh": 0},
            {"name": "rifle_wood", "mesh": 1},
        ],
        "meshes": meshes,
        "materials": [
            {"name": "gunmetal", "pbrMetallicRoughness": {
                "baseColorFactor": [0.9, 0.92, 0.95, 1.0], "baseColorTexture": {"index": 0},
                "metallicFactor": 0.85, "roughnessFactor": 0.35}},
            {"name": "wood", "pbrMetallicRoughness": {
                "baseColorFactor": [0.45, 0.28, 0.14, 1.0], "metallicFactor": 0.0, "roughnessFactor": 0.8}},
            {"name": "stand_mat", "pbrMetallicRoughness": {
                "baseColorFactor": [0.25, 0.26, 0.28, 1.0], "metallicFactor": 0.4, "roughnessFactor": 0.6},
             "doubleSided": True},
        ],
        "textures": [{"name": "gunmetal_tex", "source": 0}],
        "images": images,
        "buffers": [{"byteLength": 0}],  # filled below
        "bufferViews": views,
        "accessors": accessors,
    }
    gltf["buffers"][0]["byteLength"] = len(bin_data)
    if external:
        gltf["buffers"][0]["uri"] = "cgte_rifle.bin"
    return gltf, bytes(bin_data)

def write_glb(path):
    gltf, bin_data = build(external=False)
    js = json.dumps(gltf, separators=(",", ":")).encode()
    while len(js) % 4: js += b" "
    while len(bin_data) % 4: bin_data += b"\0"
    total = 12 + 8 + len(js) + 8 + len(bin_data)
    with open(path, "wb") as f:
        f.write(struct.pack("<III", 0x46546C67, 2, total))
        f.write(struct.pack("<II", len(js), 0x4E4F534A)); f.write(js)
        f.write(struct.pack("<II", len(bin_data), 0x004E4942)); f.write(bin_data)

def write_gltf(dirpath):
    gltf, bin_data = build(external=True)
    with open(os.path.join(dirpath, "cgte_rifle.gltf"), "w") as f:
        json.dump(gltf, f, indent=1)
    with open(os.path.join(dirpath, "cgte_rifle.bin"), "wb") as f:
        f.write(bin_data)
    with open(os.path.join(dirpath, "gunmetal.png"), "wb") as f:
        f.write(tex_bytes)

if __name__ == "__main__":
    assets = os.path.join(ROOT, "app/src/main/assets/models")
    testdata = os.path.join(ROOT, "tools/testdata")
    os.makedirs(assets, exist_ok=True); os.makedirs(testdata, exist_ok=True)
    write_glb(os.path.join(assets, "cgte_rifle.glb"))
    write_gltf(testdata)
    print("wrote", os.path.join(assets, "cgte_rifle.glb"), os.path.getsize(os.path.join(assets, "cgte_rifle.glb")), "bytes")
    print("wrote testdata in", testdata)
