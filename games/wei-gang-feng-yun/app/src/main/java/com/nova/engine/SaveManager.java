package com.nova.engine;

import android.content.Context;
import org.json.JSONArray;
import org.json.JSONObject;
import java.io.BufferedReader;
import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.InputStreamReader;
import java.util.ArrayList;
import java.util.HashMap;
import java.util.Iterator;
import java.util.List;
import java.util.Map;

/** Native save system: JSON file in app files dir. saveVersion 4 (v0.4.0 native).
 *  Old WebView localStorage is NOT readable from native code; importSaveText()
 *  migrates an exported web save (extraction_save_v1 format) pasted by the user. */
public class SaveManager {
    public static class Item {
        public String name; public int value; public double w; public int gw, gh, rarity; public String icon;
        public Item(String n,int v,double w,int gw,int gh,int r,String ic){name=n;value=v;this.w=w;this.gw=gw;this.gh=gh;rarity=r;icon=ic;}
        public JSONObject toJson()throws Exception{JSONObject o=new JSONObject();o.put("name",name);o.put("value",value);o.put("w",w);o.put("gw",gw);o.put("gh",gh);o.put("rarity",rarity);o.put("icon",icon);return o;}
        public static Item fromJson(JSONObject o){return new Item(o.optString("name","物品"),o.optInt("value",500),o.optDouble("w",1),o.optInt("gw",1),o.optInt("gh",1),o.optInt("rarity",0),o.optString("icon","📦"));}
        public Item copy(){return new Item(name,value,w,gw,gh,rarity,icon);}
    }
    public int saveVersion=19;
    public boolean touchDebug=false; // 0.9.4: on-screen touch pointer debug readout
    // 0.9.9: glTF 2.0 models (demo rifle + CC0 gun viewmodels), default ON
    public boolean gltfTest=true;
    // 0.9.6 CGTE engine demos (dormant modules; absent in old saves -> all off)
    public boolean demoTerrain=false, chunkDebug=false; // demoVoxel removed 2026-12-05 (old saves ignored)
    // 2026-12-05 裁决：实验模式改由 mods 文件夹标记检测（MainActivity.experimentMode），
    // 此字段仅保留存档兼容，不再作门控。
    public boolean testMode=false;
    // 0.9.3: big-map waypoint (absent in old saves -> no waypoint)
    public double waypointX=0, waypointZ=0; public boolean hasWaypoint=false;
    public long currency=20000;
    public List<Item> warehouse=new ArrayList<>();
    public List<String> ownedWeapons=new ArrayList<>();
    public List<String> ownedVehicles=new ArrayList<>();
    public Map<String,Boolean> attachments=new HashMap<>();
    public String loadout="assault";
    // 0.9.8: weapon equipped as primary FROM THE WAREHOUSE (buy -> warehouse,
    // equip manually). "" = use loadout preset primary (old saves).
    public String equippedPrimary="";
    public int statExtracts=0, statKills=0, statBestHaul=0, statMissions=0;
    public Map<String,Boolean> claimed=new HashMap<>();
    public double fluct=1.0;
    public Map<String,Integer> meds=new HashMap<>();
    public List<String> completedMissions=new ArrayList<>();
    public String activeMission="";
    public double playerX=-82, playerZ=82; public boolean hasPos=false;
    public int wanted=0;
    public int outfitColor=0, carColor=-1, carUpgrade=0;
    // settings
    public float sens=1.4f, vol=0.7f; public String quality="balanced";
    // 0.6 sensitivities + gyro (saveVersion 7; defaults added on 0.5 migration)
    public float sensAds=1.0f, gyroSens=1.2f, gyroSensAds=0.9f, joySens=1.0f, joyDeadzone=0.08f;
    public int gyroMode=1; // 0=关闭 1=始终开启 2=开镜时开启
    public boolean gyroSteer=false, gyroInvert=false;
    public boolean showFps=false, invertY=false, invertMove=false;
    public boolean firstPerson=true, glassBlur=true;
    // 0.9.1: pedestrians/police/hostiles OFF by default while the HK map is being
    // tested (user request); settings toggle 行人/NPC re-enables. Old saves get the
    // default via optBoolean below; everything else in the save is untouched.
    // 0.9.8: arena shooting targets are ON by default for testing (user asked
    // for people back); the settings toggle can still turn them off.
    public boolean npcsEnabled=true;
    // 0.9.8 admin ("最高者权限") - defaults = normal play, persisted in settings
    public float adminWalk=1f, adminSprint=1f, adminScale=1f, adminFlySpeed=12f, adminJump=1f, adminGrav=1f;
    public boolean adminFly=false, adminGod=false, adminInfAmmo=false, adminWindow=false;
    public String updateUrl="https://example.com/nova/version.json";
    // World/game mode kept for save compat. Block inventory / tools / enchants /
    // XP / bed removed 2026-12-05; old save fields with those names are ignored.
    public int worldMode=1;   // 0 中央对掏场 arena, 1 平地测试 flat (0.9.9 default entry)
    public int gameMode=0;    // 0 生存 survival (default), 1 创造 creative
    // Story round （维港风云）: play mode + chapter/cumulative values/ending.
    // Absent in old saves -> free mode, prologue (chapter 0), values 0.
    // saveVersion stays 19; native parses these by key name.
    public int playMode=0;        // 0 自由模式 free, 1 任务模式 mission
    public int storyChapter=0;    // 0 序章 1989 .. 5 终章 1997
    public int exposure=0, crime=0, renmai=0; // 暴露/罪行/人脉 cumulative values
    public int ending=0;          // 0 none, 1 遣返， 2 坐牢， 3 永居， 4 隐藏（被打死）
    public boolean hasLicense=false; // 证件 (unlocks Central legal gun shop)
    public int gunShopChoice=0;   // 0 none, 1 旺角黑市， 2 中环正规
    public int forks=0;           // resolved fork bitmask
    public boolean drugDone=false, drugCaught=false; // secret drug run outcome
    public String playerName="玩家"; // LAN display name
    public String buttonLayoutJson=""; // serialized layout, "" = default

    private final File file;
    public SaveManager(Context ctx){ file=new File(ctx.getFilesDir(),"nova_save.json"); load(); }

    public void load(){
        ownedWeapons.add("pistol"); ownedWeapons.add("knife");
        meds.put("bandage",0); meds.put("painkiller",0); meds.put("surgery",0); meds.put("medkit",0);
        fluct=0.9+Math.random()*0.2;
        try{
            if(file.exists()){
                String txt=readAll(file);
                if(txt!=null&&txt.trim().length()>0) applyJson(new JSONObject(txt), false);
            } else { save(); }
        }catch(Exception e){ /* keep defaults, never wipe */ }
    }
    public void save(){
        try{
            JSONObject o=new JSONObject();
            o.put("saveVersion",saveVersion); o.put("currency",currency);
            JSONArray wh=new JSONArray(); for(Item it:warehouse) wh.put(it.toJson()); o.put("warehouse",wh);
            o.put("ownedWeapons",new JSONArray(ownedWeapons)); o.put("ownedVehicles",new JSONArray(ownedVehicles));
            JSONObject at=new JSONObject(); for(Map.Entry<String,Boolean> e:attachments.entrySet()) at.put(e.getKey(),e.getValue()); o.put("attachments",at);
            o.put("loadout",loadout);
            o.put("equippedPrimary",equippedPrimary);
            JSONObject st=new JSONObject(); st.put("extracts",statExtracts); st.put("kills",statKills); st.put("bestHaul",statBestHaul); st.put("missions",statMissions); o.put("stats",st);
            JSONObject cl=new JSONObject(); for(Map.Entry<String,Boolean> e:claimed.entrySet()) cl.put(e.getKey(),e.getValue()); o.put("claimed",cl);
            o.put("fluct",fluct);
            JSONObject md=new JSONObject(); for(Map.Entry<String,Integer> e:meds.entrySet()) md.put(e.getKey(),e.getValue()); o.put("meds",md);
            o.put("completedMissions",new JSONArray(completedMissions)); o.put("activeMission",activeMission);
            o.put("playerX",playerX); o.put("playerZ",playerZ); o.put("hasPos",hasPos); o.put("wanted",wanted);
            o.put("waypointX",waypointX); o.put("waypointZ",waypointZ); o.put("hasWaypoint",hasWaypoint);
            o.put("outfitColor",outfitColor); o.put("carColor",carColor); o.put("carUpgrade",carUpgrade);
            JSONObject se=new JSONObject(); se.put("sens",sens); se.put("vol",vol); se.put("quality",quality); se.put("showFps",showFps);
            se.put("invertY",invertY); se.put("invertMove",invertMove); se.put("updateUrl",updateUrl); se.put("buttonLayoutJson",buttonLayoutJson);
            se.put("firstPerson",firstPerson); se.put("glassBlur",glassBlur);
            se.put("sensAds",sensAds); se.put("gyroSens",gyroSens); se.put("gyroSensAds",gyroSensAds);
            se.put("joySens",joySens); se.put("joyDeadzone",joyDeadzone); se.put("gyroMode",gyroMode);
            se.put("gyroSteer",gyroSteer); se.put("gyroInvert",gyroInvert);
            se.put("npcsEnabled",npcsEnabled); // 0.9.1
            se.put("touchDebug",touchDebug); // 0.9.4
            se.put("demoTerrain",demoTerrain); se.put("chunkDebug",chunkDebug); // CGTE demos
            se.put("testMode",testMode); // 2026-12-05: release/test gate (absent in old saves -> off)
            se.put("gltfTest",gltfTest); // 0.9.9 glTF models
            se.put("adminWalk",adminWalk); se.put("adminSprint",adminSprint); se.put("adminScale",adminScale);
            se.put("adminFlySpeed",adminFlySpeed); se.put("adminJump",adminJump); se.put("adminGrav",adminGrav);
            se.put("adminFly",adminFly); se.put("adminGod",adminGod); se.put("adminInfAmmo",adminInfAmmo); se.put("adminWindow",adminWindow);
            o.put("settings",se);
            // World/game mode (root level; native parses by key name)
            o.put("worldMode",worldMode); o.put("gameMode",gameMode);
            // Story round fields (root level; native parses by key name)
            o.put("playMode",playMode); o.put("storyChapter",storyChapter);
            o.put("exposure",exposure); o.put("crime",crime); o.put("renmai",renmai);
            o.put("ending",ending); o.put("hasLicense",hasLicense);
            o.put("gunShopChoice",gunShopChoice); o.put("forks",forks);
            o.put("drugDone",drugDone); o.put("drugCaught",drugCaught);
            o.put("playerName",playerName);
            FileOutputStream fos=new FileOutputStream(file); fos.write(o.toString().getBytes("UTF-8")); fos.close();
        }catch(Exception ignored){}
    }
    /** Apply a save JSON (native v4 or web v3 export). Returns true if recognized. Never clears existing data on failure. */
    public boolean applyJson(JSONObject o, boolean isImport){
        try{
            if(o.has("currency")) currency=o.optLong("currency",currency);
            else if(o.has("koen")) currency=o.optLong("koen",currency);       // web v0.2.0
            else if(o.has("money")) currency=Math.max(currency,o.optLong("money",0)); // web v0.1.0
            JSONArray wh=o.optJSONArray("warehouse");
            if(wh==null) wh=o.optJSONArray("stash");
            if(wh==null) wh=o.optJSONArray("items");
            if(wh!=null){ warehouse.clear(); for(int i=0;i<wh.length();i++) warehouse.add(Item.fromJson(wh.getJSONObject(i))); }
            JSONArray ow=o.optJSONArray("ownedWeapons");
            if(ow!=null&&ow.length()>0){ ownedWeapons.clear(); for(int i=0;i<ow.length();i++) ownedWeapons.add(ow.getString(i)); }
            JSONArray ov=o.optJSONArray("ownedVehicles");
            if(ov!=null){ ownedVehicles.clear(); for(int i=0;i<ov.length();i++) ownedVehicles.add(ov.getString(i)); }
            JSONObject at=o.optJSONObject("attachments");
            if(at!=null){ attachments.clear(); Iterator<String> it=at.keys(); while(it.hasNext()){String k=it.next(); attachments.put(k,at.optBoolean(k));} }
            if(o.has("loadout")) loadout=o.optString("loadout",loadout);
            if(o.has("equippedPrimary")) equippedPrimary=o.optString("equippedPrimary","");
            JSONObject st=o.optJSONObject("stats");
            if(st!=null){ statExtracts=st.optInt("extracts",statExtracts); statKills=st.optInt("kills",statKills); statBestHaul=st.optInt("bestHaul",statBestHaul); statMissions=st.optInt("missions",statMissions); }
            JSONObject cl=o.optJSONObject("claimed");
            if(cl!=null){ claimed.clear(); Iterator<String> it=cl.keys(); while(it.hasNext()){String k=it.next(); claimed.put(k,cl.optBoolean(k));} }
            if(o.has("fluct")) fluct=o.optDouble("fluct",fluct);
            JSONObject md=o.optJSONObject("meds");
            if(md!=null){ Iterator<String> it=md.keys(); while(it.hasNext()){String k=it.next(); meds.put(k,md.optInt(k));} }
            // web v0.2.0 flat med fields
            if(o.has("med_bandage")) meds.put("bandage",o.optInt("med_bandage"));
            if(o.has("med_painkiller")) meds.put("painkiller",o.optInt("med_painkiller"));
            if(o.has("med_surgery")) meds.put("surgery",o.optInt("med_surgery"));
            if(o.has("med_medkit")) meds.put("medkit",o.optInt("med_medkit"));
            JSONArray cm=o.optJSONArray("completedMissions");
            if(cm!=null){ completedMissions.clear(); for(int i=0;i<cm.length();i++) completedMissions.add(cm.getString(i)); }
            if(o.has("activeMission")) activeMission=o.optString("activeMission","");
            if(o.has("playerX")){ playerX=o.optDouble("playerX",playerX); playerZ=o.optDouble("playerZ",playerZ); hasPos=o.optBoolean("hasPos",true); }
            if(o.has("wanted")) wanted=o.optInt("wanted",0);
            if(o.has("hasWaypoint")){ hasWaypoint=o.optBoolean("hasWaypoint",false); waypointX=o.optDouble("waypointX",0); waypointZ=o.optDouble("waypointZ",0); }
            if(o.has("outfitColor")) outfitColor=o.optInt("outfitColor",0);
            if(o.has("carColor")) carColor=o.optInt("carColor",-1);
            if(o.has("carUpgrade")) carUpgrade=o.optInt("carUpgrade",0);
            JSONObject se=o.optJSONObject("settings");
            if(se!=null){
                sens=(float)se.optDouble("sens",sens); vol=(float)se.optDouble("vol",vol);
                quality=se.optString("quality",quality); showFps=se.optBoolean("showFps",showFps);
                invertY=se.optBoolean("invertY",invertY); invertMove=se.optBoolean("invertMove",invertMove);
                firstPerson=se.optBoolean("firstPerson",firstPerson); glassBlur=se.optBoolean("glassBlur",glassBlur);
                updateUrl=se.optString("updateUrl",updateUrl);
                sensAds=(float)se.optDouble("sensAds",sensAds); gyroSens=(float)se.optDouble("gyroSens",gyroSens);
                gyroSensAds=(float)se.optDouble("gyroSensAds",gyroSensAds); joySens=(float)se.optDouble("joySens",joySens);
                joyDeadzone=(float)se.optDouble("joyDeadzone",joyDeadzone); gyroMode=se.optInt("gyroMode",gyroMode);
                gyroSteer=se.optBoolean("gyroSteer",gyroSteer); gyroInvert=se.optBoolean("gyroInvert",gyroInvert);
                npcsEnabled=se.optBoolean("npcsEnabled",npcsEnabled); // 0.9.1, absent in old saves -> stays false
                touchDebug=se.optBoolean("touchDebug",touchDebug); // 0.9.4, absent -> false
                demoTerrain=se.optBoolean("demoTerrain",demoTerrain); chunkDebug=se.optBoolean("chunkDebug",chunkDebug); // absent -> off
                testMode=se.optBoolean("testMode",testMode); // 2026-12-05: absent in old saves -> release (off)
                gltfTest=se.optBoolean("gltfTest",gltfTest); // 0.9.9, absent -> on (default)
                adminWalk=(float)se.optDouble("adminWalk",adminWalk); adminSprint=(float)se.optDouble("adminSprint",adminSprint);
                adminScale=(float)se.optDouble("adminScale",adminScale); adminFlySpeed=(float)se.optDouble("adminFlySpeed",adminFlySpeed);
                adminJump=(float)se.optDouble("adminJump",adminJump); adminGrav=(float)se.optDouble("adminGrav",adminGrav);
                adminFly=se.optBoolean("adminFly",adminFly); adminGod=se.optBoolean("adminGod",adminGod);
                adminInfAmmo=se.optBoolean("adminInfAmmo",adminInfAmmo); adminWindow=se.optBoolean("adminWindow",adminWindow);
                if(se.has("buttonLayoutJson")) buttonLayoutJson=se.optString("buttonLayoutJson","");
                else if(se.has("buttonLayout")&&!se.isNull("buttonLayout")) buttonLayoutJson=se.getJSONObject("buttonLayout").toString(); // web layout import
            }
            // 0.7 migration (saveVersion 7 -> 8): clamp oversized joystick deadzone that
            // stacked with native deadzone and ate small pushes; everything else preserved.
            if(joyDeadzone>0.25f) joyDeadzone=0.08f;
            if(joySens<=0) joySens=1.0f;
            // 0.8.1 migration (9 -> 10): gyro PITCH sign was flipped in the engine
            // (JER-AN20 report: tilt up made the view go down). The corrected default
            // needs gyroInvert OFF, so any pre-10 save that had gyroInvert ON (as a
            // workaround for the old inverted pitch) is reset to OFF here; the toggle
            // still works afterwards as an extra flip from the corrected default.
            // Everything else (currency/warehouse/meds/settings/layout) is preserved.
            int incomingVersion=o.optInt("saveVersion",0);
            if(incomingVersion<10) gyroInvert=false;
            // 0.9.2 migration (11 -> 12): gyro YAW sign was flipped in the engine
            // (JER-AN20 report: turn left made the view go right). The corrected
            // default needs gyroInvert OFF, so any pre-12 save that had gyroInvert
            // ON (as a workaround for the old inverted yaw) is reset to OFF here;
            // the toggle still works afterwards as an extra flip of both axes from
            // the corrected default. Everything else is preserved.
            if(incomingVersion<12) gyroInvert=false;
            // 0.9 migration (10 -> 11): the world is now a 1:1-scale Hong Kong map, so
            // positions from the old 140m district are meaningless (many land in the
            // harbour). Remap to the TST waterfront spawn; native findOpenPoint also
            // validates on load. Everything else is preserved.
            if(incomingVersion<11){ playerX=20; playerZ=-525; hasPos=true; }
            // 0.9.8 migration (17 -> 18): default map is now the arena
            // "中央对掏场", so Hong Kong-era positions are remapped to the
            // team-A base spawn; arena targets default ON; equippedPrimary
            // defaults to the loadout preset ("" = preset). Currency,
            // warehouse, owned weapons, meds, settings and layout preserved.
            if(incomingVersion<18){ playerX=0; playerZ=-42; hasPos=true; npcsEnabled=true; }
            // 0.9.9 migration (18 -> 19): glTF models on by default (gltfTest
            // absent in old saves -> true). Minecraft pivot: worldMode defaults
            // to flat test world (1), gameMode to survival (0); currency/shop/
            // phone fields in old saves are simply ignored (kept in file, unused).
            worldMode=o.optInt("worldMode",worldMode); gameMode=o.optInt("gameMode",gameMode);
            // Story round fields (absent in old saves -> prologue defaults)
            playMode=o.optInt("playMode",playMode); storyChapter=o.optInt("storyChapter",storyChapter);
            exposure=o.optInt("exposure",exposure); crime=o.optInt("crime",crime); renmai=o.optInt("renmai",renmai);
            ending=o.optInt("ending",ending); hasLicense=o.optBoolean("hasLicense",hasLicense);
            gunShopChoice=o.optInt("gunShopChoice",gunShopChoice); forks=o.optInt("forks",forks);
            drugDone=o.optBoolean("drugDone",drugDone); drugCaught=o.optBoolean("drugCaught",drugCaught);
            playerName=o.optString("playerName",playerName);
            // Removed fields (xp/blockInv/chestInv/toolDur/ench/bedX) in old saves are ignored.
            saveVersion=19;
            return true;
        }catch(Exception e){ return false; }
    }
    public String exportText(){
        save();
        try{ String t=readAll(file); return t==null?"":t; }catch(Exception e){ return ""; }
    }
    public boolean importText(String txt){
        try{ JSONObject o=new JSONObject(txt.trim()); boolean ok=applyJson(o,true); if(ok) save(); return ok; }
        catch(Exception e){ return false; }
    }
    private String readAll(File f)throws Exception{
        StringBuilder sb=new StringBuilder();
        BufferedReader br=new BufferedReader(new InputStreamReader(new FileInputStream(f),"UTF-8"));
        String line; while((line=br.readLine())!=null) sb.append(line);
        br.close(); return sb.toString();
    }
    public int warehouseCells(){ int n=0; for(Item it:warehouse) n+=it.gw*it.gh; return n; }
    public long warehouseValue(){ long s=0; for(Item it:warehouse) s+=it.value; return s; }
}
