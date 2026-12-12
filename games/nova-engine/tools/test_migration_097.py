#!/usr/bin/env python3
"""0.9.7 save-migration host test (saveVersion 17, CGTE demo toggles default off, waypoint preserved).

Mirrors SaveManager.applyJson() (Java) migration rules exactly for the fields
under test, plus the fresh-install and corrupt-file paths of SaveManager.load().
The Java code is the source of truth; this is a regression mirror (same style as
test_migration_081.py / test_migration_09.py). Run: python3 tools/test_migration_097.py
"""
import copy, json, sys

fails = 0
def check(cond, msg):
    global fails
    print(("PASS " if cond else "FAIL ") + msg)
    if not cond: fails += 1

def defaults():
    return dict(
        saveVersion=17, currency=20000, warehouse=[], ownedWeapons=["pistol", "knife"],
        ownedVehicles=[], attachments={}, loadout="assault",
        stats=dict(extracts=0, kills=0, bestHaul=0, missions=0), claimed={}, fluct=1.0,
        meds=dict(bandage=0, painkiller=0, surgery=0, medkit=0),
        completedMissions=[], activeMission="", playerX=-82, playerZ=82, hasPos=False,
        wanted=0, outfitColor=0, carColor=-1, carUpgrade=0,
        waypointX=0, waypointZ=0, hasWaypoint=False,
        settings=dict(sens=1.4, vol=0.7, quality="balanced", showFps=False, invertY=False,
                      invertMove=False, updateUrl="https://example.com/nova/version.json",
                      buttonLayoutJson="", firstPerson=True, glassBlur=True, sensAds=1.0,
                      gyroSens=1.2, gyroSensAds=0.9, joySens=1.0, joyDeadzone=0.08,
                      gyroMode=1, gyroSteer=False, gyroInvert=False, npcsEnabled=False, touchDebug=False,
                      demoTerrain=False, demoVoxel=False, chunkDebug=False),
    )

def apply_json(save, o):
    """Mirror of SaveManager.applyJson (returns True if recognized)."""
    try:
        if "currency" in o: save["currency"] = o["currency"]
        elif "koen" in o: save["currency"] = o["koen"]
        elif "money" in o: save["currency"] = max(save["currency"], o["money"])
        wh = o.get("warehouse") or o.get("stash") or o.get("items")
        if wh is not None: save["warehouse"] = copy.deepcopy(wh)
        ow = o.get("ownedWeapons")
        if ow: save["ownedWeapons"] = list(ow)
        ov = o.get("ownedVehicles")
        if ov is not None: save["ownedVehicles"] = list(ov)
        if o.get("attachments") is not None: save["attachments"] = dict(o["attachments"])
        if "loadout" in o: save["loadout"] = o["loadout"]
        if o.get("stats"): save["stats"].update(o["stats"])
        if o.get("claimed") is not None: save["claimed"] = dict(o["claimed"])
        if "fluct" in o: save["fluct"] = o["fluct"]
        if o.get("meds"): save["meds"].update(o["meds"])
        for k, mk in (("med_bandage","bandage"),("med_painkiller","painkiller"),
                      ("med_surgery","surgery"),("med_medkit","medkit")):
            if k in o: save["meds"][mk] = o[k]
        if o.get("completedMissions") is not None: save["completedMissions"] = list(o["completedMissions"])
        if "activeMission" in o: save["activeMission"] = o["activeMission"]
        if "playerX" in o:
            save["playerX"] = o["playerX"]; save["playerZ"] = o.get("playerZ", save["playerZ"])
            save["hasPos"] = o.get("hasPos", True)
        if "wanted" in o: save["wanted"] = o["wanted"]
        if "hasWaypoint" in o:
            save["hasWaypoint"] = o["hasWaypoint"]; save["waypointX"] = o.get("waypointX", 0); save["waypointZ"] = o.get("waypointZ", 0)
        if "outfitColor" in o: save["outfitColor"] = o["outfitColor"]
        if "carColor" in o: save["carColor"] = o["carColor"]
        if "carUpgrade" in o: save["carUpgrade"] = o["carUpgrade"]
        se = o.get("settings")
        if se:
            st = save["settings"]
            for k in ("sens","vol","quality","showFps","invertY","invertMove","firstPerson",
                      "glassBlur","updateUrl","sensAds","gyroSens","gyroSensAds","joySens",
                      "joyDeadzone","gyroMode","gyroSteer","gyroInvert","npcsEnabled","touchDebug","demoTerrain","demoVoxel","chunkDebug"):
                if k in se: st[k] = se[k]
            if "buttonLayoutJson" in se: st["buttonLayoutJson"] = se["buttonLayoutJson"]
            elif se.get("buttonLayout") is not None: st["buttonLayoutJson"] = json.dumps(se["buttonLayout"])
        st = save["settings"]
        if st["joyDeadzone"] > 0.25: st["joyDeadzone"] = 0.08
        if st["joySens"] <= 0: st["joySens"] = 1.0
        incoming = o.get("saveVersion", 0)
        if incoming < 10: st["gyroInvert"] = False          # 0.8.1 gyro-pitch fix
        if incoming < 12: st["gyroInvert"] = False          # 0.9.2 gyro-yaw fix
        if incoming < 11:                                    # 0.9 HK map: old pos meaningless
            save["playerX"] = 20; save["playerZ"] = -525; save["hasPos"] = True
        save["saveVersion"] = 17
        return True
    except Exception:
        return False

def load_file(text):
    """Mirror of SaveManager.load(): parse error -> defaults kept, never wiped."""
    save = defaults()
    if text is None: return save          # no file -> fresh install (save() writes defaults)
    try:
        apply_json(save, json.loads(text))
    except Exception:
        pass                              # keep defaults
    return save

# (a) realistic 0.8.1 save (saveVersion 10): gyroInvert workaround ON, old-district pos,
#     no npcsEnabled field (added in 0.9.1)
v10 = {
    "saveVersion": 10, "currency": 54321,
    "warehouse": [{"name":"显卡","value":9000,"w":1.2,"gw":2,"gh":1,"rarity":4,"icon":"🎴"},
                  {"name":"医疗包","value":800,"w":0.5,"gw":1,"gh":1,"rarity":1,"icon":"🩹"}],
    "ownedWeapons": ["pistol","knife","akm"], "ownedVehicles": ["sedan"],
    "meds": {"bandage":3,"painkiller":1,"surgery":0,"medkit":2},
    "playerX": 5, "playerZ": 30, "hasPos": True, "wanted": 2,
    "settings": {"sens":1.8,"quality":"hd","gyroInvert":True,"gyroMode":1,
                 "buttonLayoutJson":"{\"btnFire\":{\"x\":0.8}}","joyDeadzone":0.3},
}
s = load_file(json.dumps(v10))
check(s["currency"] == 54321, "(a) v10 currency preserved")
check(len(s["warehouse"]) == 2 and s["warehouse"][0]["name"] == "显卡", "(a) v10 warehouse preserved")
check(s["meds"]["bandage"] == 3 and s["meds"]["medkit"] == 2, "(a) v10 meds preserved")
check(s["ownedWeapons"] == ["pistol","knife","akm"], "(a) v10 weapons preserved")
# Java rule: gyroInvert is reset only when incomingVersion<10 (the 0.8.1 build
# already applied that reset when it migrated v9->v10). So a v10 save keeps the
# toggle as-is; a genuine 0.8.1-written save has it OFF unless re-enabled.
check(s["settings"]["gyroInvert"] is False, "(a) v10 gyroInvert reset OFF (0.9.2 yaw-fix rule fires <12)")
v10["settings"]["gyroInvert"] = False
s = load_file(json.dumps(v10))
check(s["settings"]["gyroInvert"] is False, "(a) genuine 0.8.1 v10 save: gyroInvert stays OFF")
check((s["playerX"], s["playerZ"], s["hasPos"]) == (20, -525, True), "(a) v10 old pos remapped to TST waterfront")
check(s["settings"]["quality"] == "hd", "(a) v10 quality setting preserved (safe mode is session-only)")
check(s["settings"]["buttonLayoutJson"] == "{\"btnFire\":{\"x\":0.8}}", "(a) v10 button layout preserved")
check(s["settings"]["joyDeadzone"] == 0.08, "(a) oversized deadzone clamped 0.3 -> 0.08")
check(s["settings"]["npcsEnabled"] is False, "(a) npcsEnabled absent in v10 -> default OFF (0.9.1)")
check(s["saveVersion"] == 17, "(a) saveVersion -> 17")

# (b) fresh install (no save file)
s = load_file(None)
check(s["currency"] == 20000 and s["warehouse"] == [], "(b) fresh install defaults")
check(s["settings"]["npcsEnabled"] is False, "(b) fresh install: NPCs OFF by default")
check(s["hasPos"] is False, "(b) fresh install: spawn at default TST point (native findOpenPoint)")

# (c) corrupt save file -> defaults, no crash, no wipe of defaults
s = load_file("{not json!!")
check(s["currency"] == 20000 and s["saveVersion"] == 17, "(c) corrupt JSON -> defaults kept")
s = load_file("")
check(s["currency"] == 20000, "(c) empty file -> defaults kept")

# (d) v11 reload is idempotent: position NOT remapped again, user toggles kept
v11 = {
    "saveVersion": 11, "currency": 777, "playerX": 100, "playerZ": 600, "hasPos": True,
    "settings": {"npcsEnabled": True, "gyroInvert": True, "quality": "balanced"},
}
s = load_file(json.dumps(v11))
check((s["playerX"], s["playerZ"]) == (100, 600), "(d) v11 position NOT remapped on reload")
check(s["settings"]["npcsEnabled"] is True, "(d) v11 npcsEnabled=true preserved (user turned NPCs on)")
check(s["settings"]["gyroInvert"] is False, "(d) v11 gyroInvert=true reset OFF (0.9.2 yaw fix)")
s2 = load_file(json.dumps(s))  # round-trip: save() output reloaded
check((s2["playerX"], s2["playerZ"], s2["currency"]) == (100, 600, 777), "(d) v11 round-trip stable")

# (e) older v9 save (0.8): gyroInvert reset + pos remap + npcs default off
v9 = {"saveVersion": 9, "currency": 12345, "playerX": -40, "playerZ": 60, "hasPos": True,
      "settings": {"gyroInvert": True}}
s = load_file(json.dumps(v9))
check(s["settings"]["gyroInvert"] is False, "(e) v9 gyroInvert reset OFF")
check((s["playerX"], s["playerZ"]) == (20, -525), "(e) v9 pos remapped to TST")
check(s["settings"]["npcsEnabled"] is False, "(e) v9 npcsEnabled default OFF")

# (f) v12 save (written by 0.9.2 itself): gyroInvert deliberately ON must be kept
v12 = {"saveVersion": 12, "currency": 888, "playerX": 5, "playerZ": -500, "hasPos": True,
       "settings": {"gyroInvert": True}}
s = load_file(json.dumps(v12))
check(s["settings"]["gyroInvert"] is True, "(f) v12 gyroInvert=true preserved (set deliberately on 0.9.2)")
check(s["saveVersion"] == 17, "(f) v12 saveVersion -> 17")

# --- texture / batch memory estimates (printed for the report) ---
def tex_bytes(n, w, h):  # RGBA + full mipmap chain (~4/3)
    return n * w * h * 4 * 4 // 3
print("texture memory: 11 procedural @256 = %.2f MiB | @512 = %.2f MiB | 8 signs 256x64 = %.2f MiB" % (
    tex_bytes(11, 256, 256) / 1048576, tex_bytes(11, 512, 512) / 1048576, tex_bytes(8, 256, 64) / 1048576))
print("static batch vertex data: 2983 boxes x 36 verts x 17 floats x 4B = %.2f MiB (GPU buffer, CPU copy freed after upload)" % (
    2983 * 36 * 17 * 4 / 1048576))


# (e) 0.9.3: v12 save with CUSTOM button layout + gyroInvert ON (manually re-enabled
#     after 0.9.2) -> layout kept verbatim (only the DEFAULT changed in 0.9.3),
#     gyroInvert preserved (no reset rule fires for v12), waypoint defaults to none.
v12 = {
    "saveVersion": 12, "currency": 54321,
    "warehouse": [{"name":"金条","value":15000,"w":1.0,"gw":1,"gh":1,"rarity":4,"icon":"🥇"}],
    "meds": {"bandage":5,"painkiller":2,"surgery":1,"medkit":3},
    "playerX": 120, "playerZ": 600, "hasPos": True,
    "settings": {"gyroInvert": True, "buttonLayoutJson": "{\"btnFire\":{\"x\":0.5,\"y\":0.5}}", "vol": 0.7},
}
s = load_file(json.dumps(v12))
check(s["currency"] == 54321 and len(s["warehouse"]) == 1, "(e) v12 currency/warehouse preserved")
check(s["settings"]["buttonLayoutJson"] == "{\"btnFire\":{\"x\":0.5,\"y\":0.5}}", "(e) v12 CUSTOM button layout kept (0.9.3 only changed the default)")
check(s["settings"]["gyroInvert"] is True, "(e) v12 gyroInvert preserved (reset rules fire only <12)")
check(s["hasWaypoint"] is False, "(e) v12 has no waypoint -> defaults to none")
check(s["saveVersion"] == 17, "(e) saveVersion -> 17")

# (f) 0.9.3 waypoint round-trip: v13 save with waypoint set -> preserved
v13 = {"saveVersion": 13, "currency": 100, "hasWaypoint": True, "waypointX": -300.5, "waypointZ": 620.25}
s = load_file(json.dumps(v13))
check(s["hasWaypoint"] is True and s["waypointX"] == -300.5 and s["waypointZ"] == 620.25, "(f) v13 waypoint preserved")

# (g) 0.9.7: v15 save (written by 0.9.5) has no demo toggles -> all OFF, everything else preserved
v15 = {"saveVersion": 15, "currency": 31337, "playerX": 42, "playerZ": -520, "hasPos": True,
       "settings": {"touchDebug": True, "quality": "hd"}}
s = load_file(json.dumps(v15))
check(s["currency"] == 31337 and (s["playerX"], s["playerZ"]) == (42, -520), "(g) v15 currency/pos preserved")
check(s["settings"]["demoTerrain"] is False and s["settings"]["demoVoxel"] is False and s["settings"]["chunkDebug"] is False,
      "(g) v15 demo toggles absent -> default OFF (dormant)")
check(s["settings"]["touchDebug"] is True, "(g) v15 touchDebug preserved")
check(s["saveVersion"] == 17, "(g) saveVersion -> 17")

# (h) 0.9.7 round-trip: toggles ON survive a save/reload
v16 = {"saveVersion": 16, "currency": 5, "settings": {"demoTerrain": True, "chunkDebug": True}}
s = load_file(json.dumps(v16))
check(s["settings"]["demoTerrain"] is True and s["settings"]["chunkDebug"] is True and s["settings"]["demoVoxel"] is False,
      "(h) v16 demo toggles preserved")

# (i) 0.9.7: v16 save (written by 0.9.6) -> visual-only update, everything preserved
v16b = {"saveVersion": 16, "currency": 20261121, "playerX": 20, "playerZ": -525, "hasPos": True,
        "hasWaypoint": True, "waypointX": 100.0, "waypointZ": 600.0,
        "settings": {"gyroInvert": False, "npcsEnabled": False, "quality": "balanced", "demoVoxel": True}}
s = load_file(json.dumps(v16b))
check(s["currency"] == 20261121 and (s["playerX"], s["playerZ"]) == (20, -525), "(i) v16 currency/pos preserved")
check(s["hasWaypoint"] is True and s["settings"]["demoVoxel"] is True, "(i) v16 waypoint/demo toggles preserved")
check(s["settings"]["gyroInvert"] is False and s["settings"]["npcsEnabled"] is False, "(i) v16 gyro/NPC settings preserved")
check(s["saveVersion"] == 17, "(i) saveVersion -> 17")

print("RESULT:", "ALL PASS" if fails == 0 else "%d FAILURES" % fails)
sys.exit(1 if fails else 0)
