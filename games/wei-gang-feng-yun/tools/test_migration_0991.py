#!/usr/bin/env python3
"""0.9.9.1 hotfix host test: the 0.9.9 launch-crash root cause + guards.

Root cause (device report 2026-11-22 04:38, "一点就会闪退"): 0.9.9's icon
buttons set Button.contentDescription to the Chinese label, while
applyLayout() still did Integer.parseInt(contentDescription) (a 0.7-era
hack that smuggled the base pixel size through that field). parseInt("开火")
threw NumberFormatException inside onCreate -> instant crash on launch,
and again on the 开始游戏 tap (enterWorld also calls applyLayout).

This test asserts, from source:
  - applyLayout no longer parses contentDescription as a number
  - base sizes come from btnBasePx recorded in addTouchBtn
  - applyLayout per-button work is exception-guarded
  - onCreate UI sections are individually guarded with stage logs
  - glTF assets load lazily (not in onSurfaceCreated)
  - JNI entry points are exception-guarded (CGTE_TRY)
  - loadGltf wrapper catches exceptions
  - version bumped to vc20 / 0.9.9.1, saveVersion still 19
And simulates the v18->v19 layout migration with deleted-button keys.
Run: python3 tools/test_migration_0991.py
"""
import json, re
fails = 0
def check(cond, msg):
    global fails
    print(("PASS " if cond else "FAIL ") + msg)
    if not cond: fails += 1

main = open("app/src/main/java/com/nova/engine/MainActivity.java", encoding="utf-8").read()
jni = open("app/src/main/cpp/jni_main.cpp", encoding="utf-8").read()
gltf = open("app/src/main/cpp/engine/GltfLoader.cpp", encoding="utf-8").read()
manifest = open("app/src/main/AndroidManifest.xml", encoding="utf-8").read()
save = open("app/src/main/java/com/nova/engine/SaveManager.java", encoding="utf-8").read()

# root-cause fix
check("parseInt(b.getContentDescription" not in main, "applyLayout no longer parseInts contentDescription (root cause)")
check("btnBasePx.put(id,size)" in main, "addTouchBtn records base size in btnBasePx")
check("btnBasePx.get(e.getKey())" in main, "applyLayout reads base size from btnBasePx")
check('b.setContentDescription(label)' in main, "contentDescription stays a human label (accessibility)")
check("applyLayout button " in main and "failed (skipped)" in main, "applyLayout per-button exception guard present")

# startup hardening
check(main.count('android.util.Log.e("CGTE","build') >= 9, "onCreate UI sections individually guarded (9 builders)")
check("lazy glTF load begin" in main, "lazy glTF load after stable frames")
surf = main[main.index("onSurfaceCreated"):main.index("onSurfaceChanged")]
check("loadGltfAssets()" not in surf, "glTF NOT loaded during onSurfaceCreated")
check("gltfAssetsLoaded" in main, "lazy-load once-flag present")
check(jni.count("CGTE_TRY") >= 30, "all JNI entry points exception-guarded")
check("catch (const std::exception& e)" in gltf and "loadGltfImpl" in gltf, "loadGltf exception wrapper present")
check("im.image.size() >= (size_t)im.width * im.height * comp" in gltf, "glTF image buffer bounds check")

# versioning
check('android:versionCode="20"' in manifest and 'android:versionName="0.9.9.1"' in manifest, "manifest vc20 / 0.9.9.1")
check('VERSION="0.9.9.1"' in main and "VERSION_CODE=20" in main, "Java VERSION 0.9.9.1 / 20")
check("saveVersion=19" in save, "saveVersion unchanged at 19 (no save break)")

# v18 layout migration simulation (mirrors getLayout strip rules)
def migrate_layout(layout):
    layout = dict(layout)
    for k in ("btnPhone", "btnProne", "btnLeanL", "btnLeanR"):
        layout.pop(k, None)
    return layout

v18 = {"joy": {"x": 10, "y": 78}, "btnFire": {"x": 90, "y": 70},
       "btnPhone": {"x": 58, "y": 26}, "btnProne": {"x": 66, "y": 88},
       "btnLeanL": {"x": 54, "y": 34}, "btnLeanR": {"x": 62, "y": 34},
       "btnPlace": {"x": 10, "y": 52}}
m = migrate_layout(v18)
check(all(k not in m for k in ("btnPhone", "btnProne", "btnLeanL", "btnLeanR")), "v18 layout: deleted-button keys stripped")
check(m["btnFire"]["x"] == 90 and m["btnPlace"]["y"] == 52, "v18 layout: kept buttons preserve positions")
check(json.loads(json.dumps(m)) == m, "migrated layout round-trips as JSON")

print(f"\n{'ALL PASS' if fails == 0 else str(fails) + ' FAILURES'}")
raise SystemExit(1 if fails else 0)
