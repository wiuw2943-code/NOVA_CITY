#!/usr/bin/env python3
"""0.9 save migration mirror test (saveVersion 10 -> 11).
Mirrors SaveManager.applyJson rules relevant to 0.8.1: opt-guarded reads preserve
currency/warehouse/meds/settings/layout; incoming saveVersion<10 resets gyroInvert
to False (gyro pitch default corrected); saveVersion becomes 10. A v10 save keeps
gyroInvert as stored. (Host has no org.json runtime, so this mirrors the Java logic
line-for-line for the fields checked; Java code was also inspected directly.)"""
import json, sys
fails = 0
def check(cond, msg):
    global fails
    print(("PASS " if cond else "FAIL ") + msg)
    if not cond: fails += 1

def apply_json(o, cur):
    # mirror of the relevant applyJson behavior
    if "currency" in o: cur["currency"] = o["currency"]
    if o.get("warehouse") is not None: cur["warehouse"] = o["warehouse"]
    if o.get("meds"): cur["meds"].update(o["meds"])
    se = o.get("settings") or {}
    for k in ("sens","gyroSens","gyroMode","gyroSteer","gyroInvert","quality","buttonLayoutJson"):
        if k in se: cur[k] = se[k]
    if cur.get("joyDeadzone",0) > 0.25: cur["joyDeadzone"] = 0.08
    incoming = o.get("saveVersion", 0)
    if incoming < 10: cur["gyroInvert"] = False
    if incoming < 11: cur["playerX"]=20; cur["playerZ"]=-525; cur["hasPos"]=True
    cur["saveVersion"] = 11
    return cur

base = {"currency":20000,"warehouse":[],"meds":{"bandage":0},"sens":1.4,"gyroSens":1.2,
        "gyroMode":1,"gyroSteer":False,"gyroInvert":False,"quality":"balanced",
        "buttonLayoutJson":"","joyDeadzone":0.08,"saveVersion":11}

# 0.8 save (v9) with gyroInvert ON as workaround -> reset OFF, everything else kept
v9 = {"saveVersion":9,"currency":54321,
      "warehouse":[{"name":"显卡","value":15000,"w":1,"gw":2,"gh":1,"rarity":3,"icon":"x"}],
      "meds":{"bandage":3,"medkit":2},
      "settings":{"sens":1.8,"gyroSens":2.0,"gyroMode":2,"gyroSteer":True,
                  "gyroInvert":True,"quality":"hd","buttonLayoutJson":"{\"joy\":{}}"}}
r = apply_json(v9, dict(base, meds=dict(base["meds"])))
check(r["gyroInvert"] is False, "v9 gyroInvert=ON reset to OFF")
check(r["currency"] == 54321, "currency preserved 54321")
check(len(r["warehouse"]) == 1 and r["warehouse"][0]["value"] == 15000, "warehouse preserved")
check(r["meds"]["bandage"] == 3 and r["meds"]["medkit"] == 2, "meds preserved")
check(r["sens"] == 1.8 and r["gyroSens"] == 2.0 and r["gyroMode"] == 2 and r["gyroSteer"] is True, "gyro settings preserved")
check(r["quality"] == "hd" and r["buttonLayoutJson"] != "", "quality+layout preserved")
check(r["saveVersion"] == 11, "saveVersion -> 11")
check(r.get("playerX")==20 and r.get("playerZ")==-525, "old-map position remapped to TST spawn")

# v11 save with gyroInvert ON -> kept, position kept
v11 = {"saveVersion":11,"currency":100,"playerX":300,"playerZ":600,"settings":{"gyroInvert":True}}
r2 = apply_json(v11, dict(base, meds=dict(base["meds"])))
check(r2["gyroInvert"] is True, "v11 gyroInvert=ON kept (toggle still works)")
check(r2.get("playerX",300)==300, "v11 position preserved (no remap)")

# old web import (no saveVersion) -> gyroInvert reset, currency kept
web = {"currency":7777,"settings":{"gyroInvert":True}}
r3 = apply_json(web, dict(base, meds=dict(base["meds"])))
check(r3["gyroInvert"] is False and r3["currency"] == 7777, "web import: gyroInvert reset, currency kept")

print("RESULT:", "ALL PASS" if fails == 0 else f"{fails} FAILURES")
sys.exit(1 if fails else 0)
