"""Vehicle damage states: intact / damaged / wrecked GLBs + preview render.

Base car: procedural build_car from open_world_assets/generators/gen_vehicle.py
(own code, no external assets). Damage = deterministic vertex displacement on a
subdivided body mesh (front crush + seeded jitter), material darkening/charring,
wheel tilt/detach, smoke placeholder spheres. Front faces -Y, ground z=0.

Run: blender -b --factory-startup --python gen_vehicle_damage.py
"""
import json
import math
import os
import random
import sys

import bmesh
import bpy
from mathutils import Vector

HERE = os.path.dirname(os.path.abspath(__file__))
GEN = os.path.join(HERE, "..", "..", "open_world_assets", "generators")
sys.path.insert(0, os.path.abspath(GEN))
from common import clear_scene, descendants, export_glb, look_at, mat, mesh_stats, setup_render, sphere  # noqa: E402
from gen_vehicle import build_car  # noqa: E402

STATES = ("intact", "damaged", "wrecked")


def clone_materials(root, prefix):
    for obj in descendants(root):
        if obj.type != "MESH":
            continue
        for i, slot in enumerate(obj.material_slots):
            if slot.material:
                c = slot.material.copy()
                c.name = f"{prefix}_{slot.material.name}"
                obj.data.materials[i] = c


def subdivide_body(body, cuts=3):
    bm = bmesh.new()
    bm.from_mesh(body.data)
    bmesh.ops.subdivide_edges(bm, edges=bm.edges[:], cuts=cuts, use_grid_fill=True)
    bm.to_mesh(body.data)
    bm.free()


def deform(body, state):
    rng = random.Random(20261213)  # deterministic
    for v in body.data.vertices:
        x, y, z = v.co
        if state == "damaged":
            if y < -0.9:  # front crush, stronger on +X side
                t = min(1.0, (-0.9 - y) / 1.3)
                asym = 1.0 + 0.45 * (x / 0.93)
                v.co.y += 0.68 * (t ** 1.5) * asym
                v.co.x += rng.uniform(-0.04, 0.04) * t
                v.co.z += rng.uniform(-0.05, 0.05) * t
                if z > 0.7:
                    v.co.z -= 0.13 * t  # hood dip
            if z > 0.82 and y < -0.2:  # windshield frame slight sag
                v.co.z -= 0.05
        elif state == "wrecked":
            if y < -0.2:  # deep front crush
                t = min(1.0, (-0.2 - y) / 2.0)
                asym = 1.0 + 0.35 * (x / 0.93)
                v.co.y += 1.05 * (t ** 1.3) * asym
                v.co.x += rng.uniform(-0.13, 0.13) * t
                v.co.z += rng.uniform(-0.13, 0.13) * t - 0.10 * t
            if z > 0.82:  # cabin flattened + skewed
                v.co.z = 0.82 + (z - 0.82) * 0.42
                v.co.x += 0.16 * (z - 0.82) + rng.uniform(-0.03, 0.03)
            elif z > 0.35:
                v.co.z *= 0.9
    body.data.update()


def set_mat(root, match, color=None, rough=None, emission_strength=None):
    for obj in descendants(root):
        if obj.type != "MESH":
            continue
        for slot in obj.material_slots:
            m = slot.material
            if m and match in m.name:
                bsdf = m.node_tree.nodes["Principled BSDF"]
                if color is not None:
                    bsdf.inputs["Base Color"].default_value = (*color, 1.0)
                if rough is not None:
                    bsdf.inputs["Roughness"].default_value = rough
                if emission_strength is not None:
                    bsdf.inputs["Emission Strength"].default_value = emission_strength


def tweak_wheels(root, state):
    by_name = {o.name: o for o in descendants(root)}
    if state == "damaged":
        for n in ("wheel_FL", "wheel_FL_hub"):  # camber tilt + flat tyre drop
            o = by_name[n]
            o.rotation_euler.z += 0.38
            o.location.z -= 0.07
        root.rotation_euler.y = 0.035  # body lean
        root.rotation_euler.x = -0.02
        root.location.z += 0.04
    elif state == "wrecked":
        for n in ("wheel_FL", "wheel_FL_hub"):  # detached, lying flat beside car
            o = by_name[n]
            o.location.x += 1.55
            o.location.y -= 1.1
            o.location.z = 0.13
            o.rotation_euler = (0, 0, 0.4)
        for n in ("wheel_FR", "wheel_FR_hub"):
            o = by_name[n]
            o.rotation_euler.z -= 0.7
            o.location.z -= 0.12
        for n in ("wheel_RR", "wheel_RR_hub"):
            by_name[n].location.z -= 0.09
        root.rotation_euler.y = 0.07
        root.rotation_euler.x = -0.045
        root.location.z += 0.05


def add_smoke(root, state):
    dark = state == "wrecked"
    m = mat(f"{state}_smoke", (0.08, 0.08, 0.09) if dark else (0.45, 0.46, 0.48), 1.0)
    bsdf = m.node_tree.nodes["Principled BSDF"]
    bsdf.inputs["Alpha"].default_value = 0.4
    puffs = [((0.2, -1.7, 1.15), 0.55), ((0.35, -1.85, 1.6), 0.8), ((0.55, -2.0, 2.1), 1.05)]
    if dark:
        puffs = [((0.1, -1.3, 1.0), 0.8), ((0.3, -1.5, 1.6), 1.15), ((0.55, -1.7, 2.3), 1.5)]
    for i, (loc, d) in enumerate(puffs):
        sphere(f"smoke_placeholder_{i}", loc, (d, d, d * 0.8), m, segments=10, rings=8, root=root)


def build_state(state):
    root = build_car(name=f"car_{state}", color=(0.75, 0.12, 0.12))
    clone_materials(root, state)
    body = next(o for o in descendants(root) if o.name.endswith("_body"))
    if state != "intact":
        subdivide_body(body, cuts=3)
        deform(body, state)
        tweak_wheels(root, state)
        add_smoke(root, state)
    if state == "damaged":
        set_mat(root, "glass", color=(0.03, 0.045, 0.06), rough=0.65)      # dark/cracked glass
        set_mat(root, "paint", color=(0.42, 0.08, 0.08), rough=0.6)        # dulled paint
        set_mat(root, "headlight", color=(0.35, 0.33, 0.25), emission_strength=0.15)
    elif state == "wrecked":
        set_mat(root, "paint", color=(0.07, 0.06, 0.055), rough=0.95)     # charred
        set_mat(root, "glass", color=(0.01, 0.01, 0.012), rough=0.9)
        set_mat(root, "headlight", color=(0.02, 0.02, 0.02), emission_strength=0.0)
        set_mat(root, "taillight", color=(0.03, 0.01, 0.01), emission_strength=0.0)
        set_mat(root, "hub", color=(0.08, 0.08, 0.08), rough=0.9)
    return root


def main():
    clear_scene()
    stats = {}
    roots = {}
    for state in STATES:
        root = build_state(state)
        roots[state] = root
        path = os.path.join(HERE, f"vehicle_{state}.glb")
        size = export_glb(root, path)
        st = mesh_stats(descendants(root))
        st["bytes"] = size
        stats[state] = st
        for obj in descendants(root):  # free clean names for next build
            obj.name = f"{state}__{obj.name}"
        print(f"EXPORT {state}: {st}")
    # preview: three states side by side, 3/4 front view
    for i, state in enumerate(STATES):
        roots[state].location.x = (i - 1) * 4.9
        roots[state].rotation_euler.z = 0.55
    bpy.ops.mesh.primitive_plane_add(size=60, location=(0, 0, 0))
    ground = bpy.context.active_object
    ground.data.materials.append(mat("ground", (0.32, 0.33, 0.35), 0.95))
    bpy.ops.object.light_add(type="SUN", location=(6, -8, 12))
    sun = bpy.context.active_object
    sun.data.energy = 4.0
    sun.rotation_euler = (math.radians(50), 0, math.radians(35))
    bpy.ops.object.camera_add(location=(0, -19.5, 8.5))
    cam = bpy.context.active_object
    look_at(cam, Vector((0, -0.3, 0.7)))
    scene = setup_render(width=1600, height=800, samples=32, threads=4)
    scene.camera = cam
    scene.render.filepath = os.path.join(HERE, "preview_damage.png")
    bpy.ops.render.render(write_still=True)
    with open(os.path.join(HERE, "stats.json"), "w") as f:
        json.dump(stats, f, indent=2)
    print("DONE", json.dumps(stats))


if __name__ == "__main__":
    main()
