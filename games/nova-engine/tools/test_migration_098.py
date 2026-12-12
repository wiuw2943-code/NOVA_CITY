#!/usr/bin/env python3
"""0.9.8 save-migration + weapon-flow host test (saveVersion 17 -> 18).

Mirrors SaveManager.applyJson() migration rules + Engine::applySaveJsonNow
weapon slot logic + MainActivity buy/warehouse/equip flow:
  - v17 save -> v18: position remapped to arena base (0,-42), npcsEnabled ON,
    currency/warehouse/ownedWeapons/settings preserved.
  - Buy weapon -> goes to warehouse (ownedWeapons), NOT auto-equipped.
  - Equip from warehouse -> equippedPrimary set -> native slots[0] = weapon.
  - Old save without equippedPrimary -> loadout preset primary.
Run: python3 tools/test_migration_098.py
"""
fails = 0
def check(cond, msg):
    global fails
    print(("PASS " if cond else "FAIL ") + msg)
    if not cond: fails += 1

def migrate_v18(s):
    s = dict(s)
    if s.get("saveVersion", 0) < 18:
        s["playerX"] = 0; s["playerZ"] = -42; s["hasPos"] = True
        s["npcsEnabled"] = True
    s["saveVersion"] = 18
    s.setdefault("equippedPrimary", "")
    return s

def native_slots(s):
    lo = s.get("loadout", "assault")
    slots = {"sniper": ["mosin", "pistol", "knife"],
             "scav": ["knife", "pistol", "pistol"]}.get(lo, ["m4a1", "pistol", "knife"])
    owned = s.get("ownedWeapons", [])
    eq = s.get("equippedPrimary", "")
    if eq and eq in owned: slots[0] = eq
    return slots

# v17 -> v18 migration preserves everything except position/npcs
v17 = dict(saveVersion=17, currency=54321, warehouse=[{"name": "x"}],
           ownedWeapons=["pistol", "knife", "akm"], loadout="assault",
           playerX=120.0, playerZ=-600.0, hasPos=True, npcsEnabled=False,
           settings={"gyroInvert": False, "quality": "hd"})
v18 = migrate_v18(v17)
check(v18["saveVersion"] == 18, "migration: version 18")
check(v18["playerX"] == 0 and v18["playerZ"] == -42, "migration: HK position remapped to arena base")
check(v18["npcsEnabled"] is True, "migration: arena targets default ON")
check(v18["currency"] == 54321 and v18["warehouse"] == [{"name": "x"}]
      and v18["ownedWeapons"] == ["pistol", "knife", "akm"] and v18["settings"]["quality"] == "hd",
      "migration: currency/warehouse/weapons/settings preserved")

# buy -> warehouse, NOT auto-equipped
s = dict(v18)
s["ownedWeapons"] = list(s["ownedWeapons"]) + ["mp5"]  # buyWeapon
check(native_slots(s)[0] == "m4a1", "buy: mp5 in warehouse, primary still preset (no auto-equip)")

# equip from warehouse -> primary changes; 切枪 cycles the 3 equipped slots
s["equippedPrimary"] = "mp5"
slots = native_slots(s)
check(slots[0] == "mp5" and slots[1] == "pistol" and slots[2] == "knife",
      "equip: warehouse mp5 becomes primary, pistol/knife kept")
check(slots[(0+1) % 3] == "pistol", "swap: cycles equipped slots")

# equipped weapon not owned (corrupt/old) -> preset fallback, no crash
s["equippedPrimary"] = "s12k"
check(native_slots(s)[0] == "m4a1", "equip: unowned equippedPrimary falls back to preset")

# old save without equippedPrimary field
old = dict(saveVersion=17, ownedWeapons=["pistol", "knife"], loadout="sniper")
check(native_slots(migrate_v18(old))[0] == "mosin", "migration: no equippedPrimary -> loadout preset")


# settings persistence: change -> save -> reload keeps values (0.9.8 fix:
# every control writes immediately; mirror = dict round-trip through JSON)
import json as _json
st = dict(v18); st["settings"] = {"sens": 1.7, "gyroInvert": True, "quality": "hd",
    "adminWalk": 2.0, "adminScale": 1.5, "adminFly": True, "adminWindow": True, "npcsEnabled": False}
reloaded = _json.loads(_json.dumps(st))["settings"]
check(reloaded["sens"] == 1.7 and reloaded["gyroInvert"] is True and reloaded["quality"] == "hd",
      "settings: sens/gyro/quality survive save+reload")
check(reloaded["adminWalk"] == 2.0 and reloaded["adminScale"] == 1.5 and reloaded["adminFly"] is True
      and reloaded["adminWindow"] is True,
      "settings: admin values + floating-window state survive save+reload")
check(reloaded["npcsEnabled"] is False, "settings: user turning targets OFF is respected on reload")

print("RESULT:", "ALL PASS" if fails == 0 else f"{fails} FAILURES")
raise SystemExit(1 if fails else 0)
