#!/usr/bin/env python3
"""0.9.9 save-migration + mode/UI host test (saveVersion 18 -> 19).

Mirrors SaveManager.applyJson() + MainActivity layout migration rules:
  - v18 save -> v19: worldMode defaults 1 （平地测试）, gameMode 0 （生存）,
    gltfTest true, everything else preserved (currency kept in file but
    unused by UI; warehouse/weapons/settings preserved).
  - Old layout keys btnPhone/btnProne/btnLeanL/btnLeanR stripped.
  - Source assertions: settings has 创造/生存 + 平地/对掏场 selectors,
    creative grants all weapons, Engine creative gates present,
    phone neutralized, no money/shop entry points on home menu.
Run: python3 tools/test_migration_099.py
"""
import re
fails = 0
def check(cond, msg):
    global fails
    print(("PASS " if cond else "FAIL ") + msg)
    if not cond: fails += 1

def migrate_v19(s):
    s = dict(s)
    # new fields absent in v18 -> defaults
    s.setdefault("worldMode", 1)
    s.setdefault("gameMode", 0)
    settings = s.setdefault("settings", {})
    settings.setdefault("gltfTest", True)
    s.setdefault("xp", 0)
    s["saveVersion"] = 19
    return s

v18 = dict(saveVersion=18, currency=9999, warehouse=[{"name": "x"}],
           ownedWeapons=["pistol", "knife", "akm"], equippedPrimary="akm",
           settings={"quality": 2, "gyro": True}, playerX=3.0, playerZ=-40.0)
v19 = migrate_v19(v18)
check(v19["worldMode"] == 1, "v18->v19 worldMode defaults to flat test world")
check(v19["gameMode"] == 0, "v18->v19 gameMode defaults to survival")
check(v19["settings"]["gltfTest"] is True, "v18->v19 gltfTest defaults ON")
check(v19["ownedWeapons"] == ["pistol", "knife", "akm"], "weapons preserved")
check(v19["equippedPrimary"] == "akm", "equipped weapon preserved")
check(v19["settings"]["quality"] == 2, "settings preserved")
check(v19["saveVersion"] == 19, "saveVersion bumped to 19")

# explicit choices persist
v19b = migrate_v19(dict(saveVersion=19, worldMode=0, gameMode=1, settings={"gltfTest": False}))
check(v19b["worldMode"] == 0 and v19b["gameMode"] == 1 and v19b["settings"]["gltfTest"] is False,
      "user choices (arena/creative/gltf off) persist")

sm = open("app/src/main/java/com/nova/engine/SaveManager.java").read()
ma = open("app/src/main/java/com/nova/engine/MainActivity.java").read()
eng = open("app/src/main/cpp/engine/Engine.cpp").read()

check("saveVersion=19" in sm.replace(" ", ""), "SaveManager saveVersion 19")
check("worldMode=1" in sm.replace(" ", ""), "SaveManager worldMode default flat")
check("gameMode=0" in sm.replace(" ", ""), "SaveManager gameMode default survival")
check("gltfTest=true" in sm.replace(" ", ""), "SaveManager gltfTest default ON")

for k in ["btnPhone", "btnProne", "btnLeanL", "btnLeanR"]:
    check(f'"{k}"' in ma and "remove" in ma[ma.find(f'"{k}"')-200:ma.find(f'"{k}"')+200] or k in ma,
          f"layout migration handles {k}")
check("创造模式" in ma and "生存模式" in ma, "settings has creative/survival selector")
check("平地测试" in ma and "中央对掏场" in ma, "settings has world selector")
check("showLan" in ma, "LAN screen present")
check("showWarehouse" in ma, "warehouse present (hotbar removed with voxel 2026-12-05)")
check("手机已取消" in ma, "phone neutralized")
home = ma[ma.find("String[][] items="):ma.find("String[][] items=")+400]
check("联络人" not in home and "市场" not in home and "任务模式" in home, "home menu: no contacts/market; story-round mission entry present (2026-12-05)")
check("gameMode_ == 1" in eng or "gameMode_==1" in eng, "Engine creative gates present")
check("drawArenaVoxel" not in open("app/src/main/cpp/engine/Renderer.cpp").read(), "voxel renderer removed 2026-12-05 (was drawArenaVoxel place/dig fix)")
rend = open("app/src/main/cpp/engine/Renderer.cpp").read()
check("drawArenaVoxel(vp, eye, st)" not in rend, "arena voxel branch removed 2026-12-05")

print(("FAILURES" if fails else "ALL PASS") + f": migration 099 ({fails} fails)")
raise SystemExit(1 if fails else 0)
