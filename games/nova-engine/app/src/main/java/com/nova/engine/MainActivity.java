package com.nova.engine;

import android.app.Activity;
import android.app.AlertDialog;
import android.content.Intent;
import android.graphics.Color;
import android.graphics.drawable.BitmapDrawable;
import android.graphics.drawable.GradientDrawable;
import android.graphics.drawable.StateListDrawable;
import android.net.Uri;
import android.opengl.GLSurfaceView;
import android.os.Build;
import android.os.Bundle;
import android.os.Handler;
import android.os.Looper;
import android.view.Gravity;
import android.view.KeyEvent;
import android.view.MotionEvent;
import android.view.View;
import android.view.Window;
import android.view.WindowInsets;
import android.view.WindowInsetsController;
import android.view.WindowManager;
import android.hardware.Sensor;
import android.hardware.SensorEvent;
import android.hardware.SensorEventListener;
import android.hardware.SensorManager;
import android.widget.Button;
import android.widget.CheckBox;
import android.widget.EditText;
import android.widget.FrameLayout;
import android.widget.GridLayout;
import android.widget.ImageView;
import android.widget.LinearLayout;
import android.widget.ProgressBar;
import android.widget.ScrollView;
import android.widget.SeekBar;
import android.widget.TextView;
import android.widget.Toast;
import org.json.JSONArray;
import org.json.JSONObject;
import java.io.BufferedReader;
import java.io.File;
import java.io.FileOutputStream;
import java.io.InputStreamReader;
import java.net.HttpURLConnection;
import java.net.URL;
import java.util.HashMap;
import java.util.Map;
import javax.microedition.khronos.egl.EGLConfig;
import javax.microedition.khronos.opengles.GL10;

/** Merged NOVA ENGINE 0.4: C++ GLES3 engine (NativeBridge) + Java text UI.
 *  No WebView. GLSurfaceView owns EGL; C++ renders scene + real blur/refraction glass. */
public class MainActivity extends Activity {
    public static final String VERSION="0.9.9"; public static final int VERSION_CODE=19;
    private SaveManager save;
    private GLSurfaceView glView;
    private FrameLayout root, hud, homeScreen, subScreen, loadingScreen, bagScreen, pauseScreen, layoutScreen;
    private LinearLayout subBody;
    private TextView subTitle, hudHp, hudInfo, hudWeapon, hudPrompt, hudMission, hudStars, hudSpeed, hudFps, homeStats, loadTip, hudTouch;
    private TextView hudClock, hudWp, hudScore;
    private Button adminBubble; private LinearLayout adminPanel; // 0.9.8 最高者权限 floating window
    private LinearLayout hudStatusRow; private View chipBleed, chipFracture, chipPain;
    private String lastWid="";
    private android.media.SoundPool soundPool; private int sndShot=0,sndHorn=0,sndCrash=0,sndSwing=0,sndBusted=0;
    // 0.9.3 ambient/driving audio (loops + one-shots)
    private int sndEngine=0,sndRoad=0,sndWind=0,sndCity=0,sndSea=0,sndJoint=0,sndGull=0,sndStep=0,sndDoor=0,sndLand=0,sndSplash=0,sndRain=0,sndThunder=0;
    private int strEngine=0,strRoad=0,strWind=0,strCity=0,strSea=0,strRain=0; private long nextThunderMs=0; private float lastCrashVol=0.6f;
    private float lastJointZ=0; private long lastStepMs=0;
    private ProgressBar loadBar;
    private MinimapView minimap; // 0.9.9: minimap removed from HUD (kept dormant)
    private LinearLayout hotbar; private Button[] hotSlots=new Button[9]; // 0.9.9 Minecraft-style hotbar
    private static final int[] HOT_IDS={1,2,3,4,7,6,8,12,9};
    private static final String[] HOT_NAMES={"草","泥土","石头","原木","木板","沙子","玻璃","圆石","砖块"};
    private long lastDigToastMs=0;
    private JoystickView joystick;
    private final Map<String,Button> touchBtns=new HashMap<>();
    private final Handler ui=new Handler(Looper.getMainLooper());
    private boolean inGame=false, paused=false;
    // 0.9.1 crash-loop protection: a "launching.flag" file is written in onCreate and
    // deleted after 90 successfully rendered frames (or onDestroy). If it still exists
    // at the next onCreate, the previous launch died early -> safe mode for this
    // session only (smooth tier, 256 textures, no MSAA, no glass blur); the saved
    // quality setting is NOT overwritten.
    private boolean safeMode=false; private int goodFrames=0; private File launchFlag=null;
    private String editSel=null;
    private JSONObject layoutObj=null;
    private volatile JSONObject lastState=null;
    private long lastFrameNs=0;
    // 0.6 gyroscope
    private SensorManager sensorMgr; private Sensor gyroSensor; private boolean hasGyro=false;
    private volatile float gyroX=0, gyroY=0, gyroZ=0; private boolean settingsFromGame=false;
    // 0.7 gyro calibration bias (设置「陀螺仪校准」 zeroes drift)
    private volatile float gyroBiasX=0, gyroBiasY=0, gyroBiasZ=0;
    private float dp(float v){ return v*getResources().getDisplayMetrics().density; }
    private final SensorEventListener gyroListener=new SensorEventListener(){
        public void onSensorChanged(SensorEvent e){
            // low-pass smoothing (alpha 0.35) to reduce jitter; C++ applies deadzone+sensitivity
            gyroX+=(e.values[0]-gyroX)*0.35f; gyroY+=(e.values[1]-gyroY)*0.35f; gyroZ+=(e.values[2]-gyroZ)*0.35f;
        }
        public void onAccuracyChanged(Sensor s,int a){}
    };

    static final String[][] WEAPONS={
        {"akm","AKM 突击步枪","12000"},{"m4a1","M4A1 突击步枪","14000"},{"mp5","MP5 冲锋枪","9000"},
        {"s12k","S12K 霰弹枪","10000"},{"mosin","莫辛栓动狙击枪","16000"},{"pistol","手枪","3000"},{"knife","军刀","1000"}};
    static String weaponName(String id){ for(String[] w:WEAPONS) if(w[0].equals(id)) return w[1]; return id; }
    static long weaponPrice(String id){ for(String[] w:WEAPONS) if(w[0].equals(id)) return Long.parseLong(w[2]); return 3000; }
    static final String[][] MISSIONS={
        {"m1","冲到中央楼","跑到地图中央的楼（黄点）","对掏场","2000"},
        {"m2","收集物资","搜刮任意 3 个物资","对掏场","3000"},
        {"m3","冲到对面基地","跑到对面 B 队基地（黄点）","对掏场","3000"}};

    /** 0.9.5 iOS-26-style liquid glass (Java Views cannot do true backdrop
     *  blur cheaply, so this is a layered fake: translucent vertical gradient
     *  + bright rim stroke + top specular highlight; the in-game GL glass
     *  keeps the real FBO blur/refraction). Static drawables only. */
    private GradientDrawable glass(int alpha,int stroke){
        int topA=Math.min(255,alpha+55), botA=Math.min(255,alpha+15);
        GradientDrawable d=new GradientDrawable(GradientDrawable.Orientation.TOP_BOTTOM,
            new int[]{Color.argb(topA,196,214,236), Color.argb(botA,52,72,104)});
        d.setCornerRadius(36);
        d.setStroke(2,Color.argb(Math.min(255,stroke+40),255,255,255)); return d;
    }
    /** Layered liquid glass: gradient body + rim light + top specular band. */
    private android.graphics.drawable.LayerDrawable liquidGlass(int alpha,int radius){
        GradientDrawable body=new GradientDrawable(GradientDrawable.Orientation.TOP_BOTTOM,
            new int[]{Color.argb(Math.min(255,alpha+60),205,222,242), Color.argb(Math.min(255,alpha+18),56,78,112)});
        body.setCornerRadius(radius);
        GradientDrawable rim=new GradientDrawable();
        rim.setColor(Color.TRANSPARENT); rim.setCornerRadius(radius);
        rim.setStroke(2,Color.argb(190,255,255,255));
        GradientDrawable spec=new GradientDrawable(GradientDrawable.Orientation.TOP_BOTTOM,
            new int[]{Color.argb(110,255,255,255), Color.argb(0,255,255,255)});
        spec.setCornerRadius(radius);
        android.graphics.drawable.LayerDrawable l=new android.graphics.drawable.LayerDrawable(
            new android.graphics.drawable.Drawable[]{body,spec,rim});
        l.setLayerInset(1,3,3,3,Math.max(6,radius)); // specular only near top edge
        return l;
    }
    /** Liquid-glass button: normal / pressed (brighter) states. */
    private StateListDrawable liquidBtnBg(int radius){
        StateListDrawable s=new StateListDrawable();
        s.addState(new int[]{android.R.attr.state_pressed},liquidGlass(150,radius));
        s.addState(new int[]{},liquidGlass(70,radius));
        return s;
    }
    /** 0.8: neon menu button background (pressed/focused = pink glow stroke). */
    private StateListDrawable neonBtnBg(){
        GradientDrawable normal=glass(55,110);
        GradientDrawable pressed=new GradientDrawable();
        pressed.setColor(Color.argb(150,60,10,40)); pressed.setCornerRadius(36);
        pressed.setStroke(3,Icons.PINK);
        GradientDrawable focused=new GradientDrawable();
        focused.setColor(Color.argb(130,10,40,60)); focused.setCornerRadius(36);
        focused.setStroke(3,Icons.CYAN);
        StateListDrawable s=new StateListDrawable();
        s.addState(new int[]{android.R.attr.state_pressed},pressed);
        s.addState(new int[]{android.R.attr.state_focused},focused);
        s.addState(new int[]{},normal);
        return s;
    }
    /** 0.8: attach a drawn icon bitmap to the left of a text view / button. */
    private void iconLeft(TextView v, android.graphics.Bitmap bmp, int padPx){
        BitmapDrawable d=new BitmapDrawable(getResources(),bmp);
        d.setBounds(0,0,bmp.getWidth(),bmp.getHeight());
        v.setCompoundDrawables(d,null,null,null);
        v.setCompoundDrawablePadding(padPx);
    }
    private ImageView rowIcon(android.graphics.Bitmap bmp,int sizePx){
        ImageView iv=new ImageView(this); iv.setImageBitmap(bmp);
        iv.setLayoutParams(new LinearLayout.LayoutParams(sizePx,sizePx));
        iv.setPadding(4,4,4,4); return iv;
    }
    private View statusChip(String key,String label,int color){
        LinearLayout chip=new LinearLayout(this); chip.setOrientation(LinearLayout.HORIZONTAL);
        chip.setBackground(glass(70,120)); chip.setPadding(10,5,12,5);
        chip.addView(rowIcon(Icons.status(key,36),36));
        TextView t=mkText(label,12,color); chip.addView(t);
        LinearLayout.LayoutParams p=new LinearLayout.LayoutParams(-2,-2); p.setMargins(0,0,8,0);
        chip.setLayoutParams(p); chip.setVisibility(View.GONE);
        return chip;
    }
    private Button mkBtn(String text,int textSize){
        Button b=new Button(this); b.setText(text); b.setTextColor(Color.WHITE); b.setTextSize(textSize);
        b.setTypeface(android.graphics.Typeface.DEFAULT_BOLD);
        b.setShadowLayer(4,0,2,Color.BLACK);
        b.setMinWidth(0); b.setMinHeight(0); b.setMinimumWidth(0); b.setMinimumHeight(0);
        b.setSingleLine(true); b.setEllipsize(null); // 0.7: never truncate labels to 1 char
        b.setIncludeFontPadding(false); b.setPadding(6,2,6,2);
        b.setBackground(liquidBtnBg(36)); b.setAllCaps(false); return b;
    }
    private TextView mkText(String t,int size,int color){
        TextView v=new TextView(this); v.setText(t); v.setTextSize(size); v.setTextColor(color); return v;
    }
    private void toast(String s){ Toast.makeText(this,s,Toast.LENGTH_SHORT).show(); }
    private void hideBars(){
        if(Build.VERSION.SDK_INT>=30){
            WindowInsetsController c=getWindow().getInsetsController();
            if(c!=null){ c.hide(WindowInsets.Type.statusBars()|WindowInsets.Type.navigationBars());
                c.setSystemBarsBehavior(WindowInsetsController.BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE); }
        } else {
            getWindow().getDecorView().setSystemUiVisibility(View.SYSTEM_UI_FLAG_FULLSCREEN|View.SYSTEM_UI_FLAG_HIDE_NAVIGATION
                |View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY|View.SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN|View.SYSTEM_UI_FLAG_LAYOUT_HIDE_NAVIGATION|View.SYSTEM_UI_FLAG_LAYOUT_STABLE);
        }
    }
    @Override public void onWindowFocusChanged(boolean f){ super.onWindowFocusChanged(f); if(f) hideBars(); }

    private void pushSettingsToNative(){
        if(!NativeBridge.LOADED) return;
        String effQuality = safeMode ? "smooth" : save.quality; // 0.9.1 safe mode (session-only)
        boolean effGlass = save.glassBlur && !safeMode;
        try{ NativeBridge.nativeSetSafeMode(safeMode); }catch(Throwable ignored){}
        try{ NativeBridge.nativeSetNpcsEnabled(save.npcsEnabled); }catch(Throwable ignored){}
        try{ NativeBridge.nativeSetDemoMode(save.demoTerrain?1:(save.demoVoxel?2:0), save.chunkDebug); }catch(Throwable ignored){} // 0.9.6 CGTE demos
        try{ NativeBridge.nativeSetGltfEnabled(save.gltfTest); }catch(Throwable ignored){} // 0.9.9 glTF models
        try{ NativeBridge.nativeSetWorldMode(save.worldMode); NativeBridge.nativeSetGameMode(save.gameMode); }catch(Throwable ignored){} // 0.9.9 modes
        try{ NativeBridge.nativeSetAdmin(save.adminWalk,save.adminSprint,save.adminScale,save.adminFly,save.adminFlySpeed,save.adminJump,save.adminGrav,save.adminGod,save.adminInfAmmo); }catch(Throwable ignored){} // 0.9.8 admin
        NativeBridge.nativeSetSettingsEx(save.sens, save.sensAds, save.gyroSens, save.gyroSensAds,
            save.joySens, save.joyDeadzone, hasGyro?save.gyroMode:0, save.gyroSteer, save.gyroInvert,
            save.invertY, save.invertMove, effQuality, effGlass, save.firstPerson);
        if(joystick!=null){ joystick.sens=save.joySens; joystick.deadzone=save.joyDeadzone; }
    }
    private void pushSaveToNative(){
        if(!NativeBridge.LOADED) return;
        try{ NativeBridge.nativeApplySave(save.exportText()); }catch(Throwable ignored){}
        try{ NativeBridge.nativeSetWaypoint((float)save.waypointX,(float)save.waypointZ,save.hasWaypoint); }catch(Throwable ignored){}
        pushSettingsToNative();
    }
    /** 0.9.9: load glTF models from APK assets/models/. Files are grouped by
     *  stem: <name>.glb|.gltf (+ .cga encrypted variant) is the main file,
     *  <name>.bin / <name>.png / <name>.jpg are aux files. Decryption of .cga
     *  happens in native code (AssetCrypt.h); failures are logged and ignored
     *  (procedural fallback). */
    private void loadGltfAssets(){
        if(!NativeBridge.LOADED) return;
        try{
            android.content.res.AssetManager am=getAssets();
            String[] files=am.list("models");
            if(files==null) return;
            java.util.Map<String,String> mains=new java.util.HashMap<String,String>();
            java.util.Map<String,java.util.List<String>> auxs=new java.util.HashMap<String,java.util.List<String>>();
            for(String f: files){
                String lf=f.toLowerCase();
                String stem=f;
                boolean enc=lf.endsWith(".cga");
                if(enc) stem=f.substring(0,f.length()-4);
                int dot=stem.lastIndexOf('.'); if(dot<=0) continue;
                String base=stem.substring(0,dot), ext=stem.substring(dot+1).toLowerCase();
                if(ext.equals("glb")||ext.equals("gltf")) mains.put(base,f);
                else { if(!auxs.containsKey(base)) auxs.put(base,new java.util.ArrayList<String>()); auxs.get(base).add(f); }
            }
            for(java.util.Map.Entry<String,String> e: mains.entrySet()){
                String base=e.getKey();
                byte[] main=readAsset(am,"models/"+e.getValue());
                if(main==null) continue;
                java.util.List<String> al=auxs.get(base);
                String[] anames=new String[al==null?0:al.size()]; byte[][] adata=new byte[anames.length][];
                for(int i=0;i<anames.length;i++){
                    String af=al.get(i);
                    anames[i]=af.endsWith(".cga")?af.substring(0,af.length()-4):af; // native aux lookup uses plain names
                    adata[i]=readAsset(am,"models/"+af);
                }
                boolean ok=NativeBridge.nativeLoadGltf(base,main,anames,adata);
                android.util.Log.i("NOVA_ENGINE","glTF "+base+" load="+(ok?"ok":"FAILED (procedural fallback)"));
            }
        }catch(Throwable t){ android.util.Log.e("NOVA_ENGINE","loadGltfAssets failed",t); }
    }
    private byte[] readAsset(android.content.res.AssetManager am,String path){
        try{ java.io.InputStream in=am.open(path); java.io.ByteArrayOutputStream bo=new java.io.ByteArrayOutputStream();
            byte[] buf=new byte[65536]; int n; while((n=in.read(buf))>0) bo.write(buf,0,n); in.close(); return bo.toByteArray();
        }catch(Exception e){ return null; }
    }
    /** Merge native gameplay export (currency/kills/bag/missions) into Java save. */
    private void pullNativeToSave(){
        try{
            String js=NativeBridge.nativeExportJson();
            JSONObject o=new JSONObject(js);
            save.currency=o.optLong("currency",save.currency);
            save.statKills=o.optInt("kills",save.statKills);
            save.wanted=o.optInt("wanted",save.wanted);
            if(o.has("playerX")){ save.playerX=o.optDouble("playerX",save.playerX); save.playerZ=o.optDouble("playerZ",save.playerZ); save.hasPos=true; }
            JSONObject md=o.optJSONObject("meds");
            if(md!=null){ save.meds.put("bandage",md.optInt("bandage",0)); save.meds.put("painkiller",md.optInt("painkiller",0));
                save.meds.put("surgery",md.optInt("surgery",0)); save.meds.put("medkit",md.optInt("medkit",0)); }
            save.activeMission=o.optString("activeMission",save.activeMission);
            JSONArray cm=o.optJSONArray("completedMissions");
            if(cm!=null){ save.completedMissions.clear(); for(int i=0;i<cm.length();i++) save.completedMissions.add(cm.getString(i)); }
            // 0.9.9 Minecraft pivot: merge native-owned inventory/XP/enchants
            save.worldMode=o.optInt("worldMode",save.worldMode); save.gameMode=o.optInt("gameMode",save.gameMode);
            save.xp=o.optInt("xp",save.xp);
            JSONArray bi=o.optJSONArray("blockInv"); if(bi!=null) for(int i=0;i<Math.min(64,bi.length());i++) save.blockInv[i]=bi.optInt(i,0);
            JSONArray ci=o.optJSONArray("chestInv"); if(ci!=null) for(int i=0;i<Math.min(64,ci.length());i++) save.chestInv[i]=ci.optInt(i,0);
            JSONArray td=o.optJSONArray("toolDur"); if(td!=null) for(int i=0;i<Math.min(64,td.length());i++) save.toolDur[i]=td.optInt(i,0);
            JSONArray en=o.optJSONArray("ench"); if(en!=null) save.enchJson=en.toString();
            if(o.has("bedX")){ save.bedX=o.optDouble("bedX",0); save.bedZ=o.optDouble("bedZ",0); save.hasBed=true; }
            JSONArray bag=o.optJSONArray("bagItems");
            if(bag!=null) for(int i=0;i<bag.length();i++){
                SaveManager.Item it=SaveManager.Item.fromJson(bag.getJSONObject(i));
                if(save.warehouseCells()+it.gw*it.gh<=64) save.warehouse.add(it);
            }
            save.save();
        }catch(Exception ignored){}
    }

    @Override protected void onCreate(Bundle savedInstanceState){
        super.onCreate(savedInstanceState);
        // 0.9.1: launch-flag crash-loop detection (see field comment). Stage logs use
        // tag NOVA_ENGINE so a logcat capture shows exactly how far startup got.
        try{
            launchFlag=new File(getFilesDir(),"launching.flag");
            if(launchFlag.exists()){ safeMode=true;
                android.util.Log.w("NOVA_ENGINE","previous launch never reached stable frames -> SAFE MODE this session"); }
            new FileOutputStream(launchFlag).close();
        }catch(Exception e){ android.util.Log.e("NOVA_ENGINE","launch flag error",e); }
        android.util.Log.i("NOVA_ENGINE","onCreate v"+VERSION+" safeMode="+safeMode+" nativeLoaded="+NativeBridge.LOADED);
        if(safeMode) ui.post(() -> toast("检测到上次启动异常，已进入安全模式（流畅画质）。稳定后下次启动自动恢复。"));
        requestWindowFeature(Window.FEATURE_NO_TITLE);
        getWindow().setFlags(WindowManager.LayoutParams.FLAG_FULLSCREEN,WindowManager.LayoutParams.FLAG_FULLSCREEN);
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        if(Build.VERSION.SDK_INT>=28){
            WindowManager.LayoutParams lp=getWindow().getAttributes();
            lp.layoutInDisplayCutoutMode=WindowManager.LayoutParams.LAYOUT_IN_DISPLAY_CUTOUT_MODE_SHORT_EDGES;
            getWindow().setAttributes(lp);
        }
        save=new SaveManager(this);
        sensorMgr=(SensorManager)getSystemService(SENSOR_SERVICE);
        if(sensorMgr!=null){ gyroSensor=sensorMgr.getDefaultSensor(Sensor.TYPE_GYROSCOPE); hasGyro=gyroSensor!=null; }
        initSounds();
        root=new FrameLayout(this);
        glView=new GLSurfaceView(this);
        glView.setEGLContextClientVersion(3);
        glView.setRenderer(new GLSurfaceView.Renderer(){
            public void onSurfaceCreated(GL10 gl,EGLConfig cfg){
                try{
                    android.util.Log.i("NOVA_ENGINE","onSurfaceCreated safeMode="+safeMode);
                    if(!NativeBridge.LOADED){ android.util.Log.e("NOVA_ENGINE","native lib not loaded, skip init"); return; }
                    NativeBridge.nativeSetSafeMode(safeMode);
                    NativeBridge.nativeSetNpcsEnabled(save.npcsEnabled);
                    int w=glView.getWidth(), h=glView.getHeight();
                    boolean ok=NativeBridge.nativeInit(w>0?w:2340,h>0?h:1080);
                    android.util.Log.i("NOVA_ENGINE","nativeInit ok="+ok);
                    pushSaveToNative();
                    loadGltfAssets(); // 0.9.9: glTF models from assets/models (encrypted .cga or plain)
                    lastFrameNs=System.nanoTime();
                }catch(Throwable t){ android.util.Log.e("NOVA_ENGINE","onSurfaceCreated failed",t); }
            }
            public void onSurfaceChanged(GL10 gl,int w,int h){ if(NativeBridge.LOADED) try{ NativeBridge.nativeResize(w,h); }catch(Throwable ignored){} }
            public void onDrawFrame(GL10 gl){
                if(!NativeBridge.LOADED) return;
                try{
                    long now=System.nanoTime();
                    float dt=lastFrameNs==0?0.016f:(now-lastFrameNs)/1e9f;
                    lastFrameNs=now;
                    if(inGame&&!paused){
                        NativeBridge.nativeSetJoy(joystick!=null?joystick.dx:0, joystick!=null?joystick.dy:0);
                        NativeBridge.nativeSetTouchLook(lookId>=0); // 0.9.8 P0: gyro pauses while touch-looking
                        // 0.7: gyro ADDS to touch look (both feed camYaw/fpPitch in C++), never blocks it
                        if(hasGyro&&save.gyroMode!=0) NativeBridge.nativeGyro(gyroX-gyroBiasX,gyroY-gyroBiasY,gyroZ-gyroBiasZ,dt);
                        NativeBridge.nativeFrame(dt);
                    } else {
                        // still render home background scene slowly? keep last frame: render with tiny dt paused by not stepping:
                        NativeBridge.nativeFrame(0.0f);
                    }
                    // 0.9.1: after 90 clean frames the launch counts as stable -> clear flag
                    if(goodFrames<90){ goodFrames++; if(goodFrames==90){
                        try{ if(launchFlag!=null) launchFlag.delete(); }catch(Exception ignored){}
                        android.util.Log.i("NOVA_ENGINE","stable: launch flag cleared"); } }
                }catch(Throwable t){ android.util.Log.e("NOVA_ENGINE","onDrawFrame failed",t); }
            }
        });
        glView.setRenderMode(GLSurfaceView.RENDERMODE_CONTINUOUSLY);
        root.addView(glView,new FrameLayout.LayoutParams(-1,-1));
        // 0.9.3: look-drag moved to Activity.dispatchTouchEvent (see below).
        // User repro: joystick FIRST then look finger = camera dead; look first
        // = both work. The glView listener only saw pointers that survived
        // dispatch through the HUD layer; when the joystick grabbed the first
        // pointer, later pointers could be swallowed before reaching glView.
        // Activity-level observation sees EVERY pointer regardless of order.
        buildHud(); buildHome(); buildSub(); buildLoading(); buildBag(); buildPause(); buildLayoutEditor(); buildMap(); buildAdminWindow();
        setContentView(root);
        hideBars();
        showHome();
        ui.post(hudLoop);
        checkUpdate(false);
    }
    @Override protected void onDestroy(){
        try{ if(launchFlag!=null) launchFlag.delete(); }catch(Exception ignored){}
        super.onDestroy();
    }
    @Override protected void onPause(){ super.onPause(); glView.onPause();
        if(sensorMgr!=null) sensorMgr.unregisterListener(gyroListener);
        if(inGame) pullNativeToSave(); if(save!=null) save.save(); }
    @Override protected void onResume(){ super.onResume(); glView.onResume(); hideBars();
        if(sensorMgr!=null&&gyroSensor!=null) sensorMgr.registerListener(gyroListener,gyroSensor,SensorManager.SENSOR_DELAY_GAME); }
    // ---------- 0.9.3 multi-touch look (Activity level), 0.9.4 hardened ----------
    // Observes every MotionEvent before views consume them. A pointer that
    // lands on empty screen (not on joystick/buttons/minimap) becomes the
    // look pointer, tracked by ID; its MOVE deltas go to nativeLook and ADD
    // with gyro in C++. Works whether joystick or look finger goes down first.
    //
    // 0.9.4 device-failure audit (JER-AN20: "走的时候又不能转动视角了，然后
    // 一直转动不了" — mirror test passed, real device failed). Root causes
    // found in the 0.9.3 code:
    //  (a) STUCK lookId: the whole handler was gated by `inGame&&!paused`, so
    //      if the look finger lifted while a pause/settings transition flipped
    //      `paused`, the UP was never processed and lookId stayed set forever;
    //      every later finger was then ignored (lookId>=0) — "一直转动不了".
    //      ACTION_CANCEL had the same hole (its actionIndex is 0, so a look
    //      pointer with any other ID was never cleared).
    //  (b) COORDINATE MISMATCH: onControl() added the decor view's screen
    //      location to window-relative event coords. With the punch-hole
    //      cutout + immersive mode on Huawei the decor offset is not reliably
    //      (0,0), so the right-side look finger could be misclassified as
    //      "on a button" (buttons are dense there) and never adopted.
    // Fixes: raw screen coords everywhere (getRawX/Y vs getLocationOnScreen),
    // unconditional clear on CANCEL / when not in game, and SELF-HEALING
    // adoption: on every MOVE, if there is no valid look pointer, adopt any
    // still-down non-control pointer. A missed DOWN can no longer wedge it.
    private int lookId=-1; private float lookLX=0, lookLY=0;
    private String touchDebugStr="";
    private boolean onControlRaw(float sx,float sy){
        int[] loc=new int[2];
        if(joystick!=null&&joystick.getVisibility()==View.VISIBLE){
            joystick.getLocationOnScreen(loc);
            if(sx>=loc[0]&&sx<=loc[0]+joystick.getWidth()&&sy>=loc[1]&&sy<=loc[1]+joystick.getHeight()) return true;
        }
        if(minimap!=null&&minimap.getVisibility()==View.VISIBLE){
            minimap.getLocationOnScreen(loc);
            if(sx>=loc[0]&&sx<=loc[0]+minimap.getWidth()&&sy>=loc[1]&&sy<=loc[1]+minimap.getHeight()) return true;
        }
        if(adminBubble!=null&&adminBubble.getVisibility()==View.VISIBLE){
            adminBubble.getLocationOnScreen(loc);
            if(sx>=loc[0]&&sx<=loc[0]+adminBubble.getWidth()&&sy>=loc[1]&&sy<=loc[1]+adminBubble.getHeight()) return true;
        }
        if(hotbar!=null&&hotbar.getVisibility()==View.VISIBLE){
            hotbar.getLocationOnScreen(loc);
            if(sx>=loc[0]&&sx<=loc[0]+hotbar.getWidth()&&sy>=loc[1]&&sy<=loc[1]+hotbar.getHeight()) return true;
        }
        if(adminPanel!=null&&adminPanel.getVisibility()==View.VISIBLE){
            adminPanel.getLocationOnScreen(loc);
            if(sx>=loc[0]&&sx<=loc[0]+adminPanel.getWidth()&&sy>=loc[1]&&sy<=loc[1]+adminPanel.getHeight()) return true;
        }
        for(Button b:touchBtns.values()){
            if(b.getVisibility()!=View.VISIBLE) continue;
            b.getLocationOnScreen(loc);
            if(sx>=loc[0]&&sx<=loc[0]+b.getWidth()&&sy>=loc[1]&&sy<=loc[1]+b.getHeight()) return true;
        }
        return false;
    }
    // 0.9.8 P0 ROOT CAUSE (device: walk forward -> auto pitch-up "龙抬头",
    // walk blocks look, look blocks walk): when the joystick thumb pushes
    // UP past the joystick view's top edge, onControlRaw() said "not on a
    // control", so the MOVE self-heal ADOPTED THE JOYSTICK POINTER as the
    // look pointer. Pushing forward (dy<0) then drove fpPitch up forever,
    // and the real look finger was ignored (lookId already set). Fixes:
    // never adopt the joystick's own pointer ID, and drop a look pointer
    // that is currently inside the (inflated) joystick area.
    private boolean inJoystickArea(float sx,float sy){
        if(joystick==null||joystick.getVisibility()!=View.VISIBLE) return false;
        int[] loc=new int[2]; joystick.getLocationOnScreen(loc);
        float m=90; // thumb overshoot margin (px)
        return sx>=loc[0]-m&&sx<=loc[0]+joystick.getWidth()+m&&sy>=loc[1]-m&&sy<=loc[1]+joystick.getHeight()+m;
    }
    private void adoptLook(MotionEvent e,int skipIdx){
        int joyId=joystick!=null?joystick.joyPointerId():-1;
        for(int k=0;k<e.getPointerCount();k++){
            if(k==skipIdx) continue;
            if(e.getPointerId(k)==joyId) continue; // never steal the joystick finger
            if(!onControlRaw(e.getRawX(k),e.getRawY(k))&&!inJoystickArea(e.getRawX(k),e.getRawY(k))){ lookId=e.getPointerId(k); lookLX=e.getRawX(k); lookLY=e.getRawY(k); return; }
        }
        lookId=-1;
    }
    @Override public boolean dispatchTouchEvent(MotionEvent e){
        int act=e.getActionMasked();
        if(!inGame||paused||!NativeBridge.LOADED){
            lookId=-1; // never carry a stale look pointer across pause/menu
            return super.dispatchTouchEvent(e);
        }
        if(act==MotionEvent.ACTION_DOWN||act==MotionEvent.ACTION_POINTER_DOWN){
            int i=e.getActionIndex();
            if(lookId<0&&!onControlRaw(e.getRawX(i),e.getRawY(i))){
                lookId=e.getPointerId(i); lookLX=e.getRawX(i); lookLY=e.getRawY(i);
            }
        } else if(act==MotionEvent.ACTION_MOVE){
            int i=lookId>=0?e.findPointerIndex(lookId):-1;
            // 0.9.8 P0: a look pointer inside the joystick area is the thumb, drop it
            if(i>=0&&inJoystickArea(e.getRawX(i),e.getRawY(i))){ lookId=-1; i=-1; }
            if(i<0){ adoptLook(e,-1); i=lookId>=0?e.findPointerIndex(lookId):-1; } // self-heal
            if(i>=0){ NativeBridge.nativeLook(e.getRawX(i)-lookLX,e.getRawY(i)-lookLY); lookLX=e.getRawX(i); lookLY=e.getRawY(i); }
        } else if(act==MotionEvent.ACTION_CANCEL){
            lookId=-1;
        } else if(act==MotionEvent.ACTION_UP||act==MotionEvent.ACTION_POINTER_UP){
            int i=e.getActionIndex();
            if(e.getPointerId(i)==lookId) adoptLook(e,i);
        }
        if(joystick!=null) joystick.lookPointerId=lookId; // 0.9.8 P0: joystick self-heal must not steal the look finger
        if(save!=null&&save.touchDebug){
            int joyId=joystick!=null?joystick.joyPointerId():-1;
            StringBuilder sb=new StringBuilder("触控调试 视角id=").append(lookId).append(" 摇杆id=").append(joyId).append(" 指针:");
            for(int k=0;k<e.getPointerCount();k++){
                int pid=e.getPointerId(k);
                String role=pid==lookId?"视角":(pid==joyId?"摇杆":(onControlRaw(e.getRawX(k),e.getRawY(k))?"控制":"空闲"));
                sb.append(" [id").append(pid).append(" ").append(role)
                  .append(" ").append((int)e.getRawX(k)).append(",").append((int)e.getRawY(k)).append("]");
            }
            touchDebugStr=sb.toString();
            if(hudTouch!=null) hudTouch.setText(touchDebugStr);
        }
        return super.dispatchTouchEvent(e);
    }
    @Override public void onBackPressed(){ if(inGame) pauseGame(); else super.onBackPressed(); }
    @Override public boolean onKeyDown(int code,KeyEvent e){
        switch(code){
            case KeyEvent.KEYCODE_W: NativeBridge.nativeSetJoy(joystick.dx,-1); return true;
            case KeyEvent.KEYCODE_S: NativeBridge.nativeSetJoy(joystick.dx,1); return true;
            case KeyEvent.KEYCODE_A: NativeBridge.nativeSetJoy(-1,joystick.dy); return true;
            case KeyEvent.KEYCODE_D: NativeBridge.nativeSetJoy(1,joystick.dy); return true;
            case KeyEvent.KEYCODE_SPACE: NativeBridge.nativeSetBtn("jump",true); return true;
            case KeyEvent.KEYCODE_E: NativeBridge.nativeAction("door"); return true;
            case KeyEvent.KEYCODE_F: NativeBridge.nativeAction("car"); return true;
            case KeyEvent.KEYCODE_R: NativeBridge.nativeAction("reload"); return true;
            case KeyEvent.KEYCODE_H: NativeBridge.nativeAction("med"); return true;
            case KeyEvent.KEYCODE_V: NativeBridge.nativeAction("view"); save.firstPerson=!save.firstPerson; save.save(); return true;
            case KeyEvent.KEYCODE_1: NativeBridge.nativeAction("slot0"); return true;
            case KeyEvent.KEYCODE_2: NativeBridge.nativeAction("slot1"); return true;
            case KeyEvent.KEYCODE_3: NativeBridge.nativeAction("slot2"); return true;
            case KeyEvent.KEYCODE_TAB: showBag(); return true;
            case KeyEvent.KEYCODE_ESCAPE: pauseGame(); return true;
        }
        return super.onKeyDown(code,e);
    }
    @Override public boolean onKeyUp(int code,KeyEvent e){
        switch(code){
            case KeyEvent.KEYCODE_W: case KeyEvent.KEYCODE_S: NativeBridge.nativeSetJoy(joystick.dx,0); return true;
            case KeyEvent.KEYCODE_A: case KeyEvent.KEYCODE_D: NativeBridge.nativeSetJoy(0,joystick.dy); return true;
            case KeyEvent.KEYCODE_SPACE: NativeBridge.nativeSetBtn("jump",false); return true;
        }
        return super.onKeyUp(code,e);
    }

    // ---------- HUD ----------
    private FrameLayout.LayoutParams lp(int w,int h,int grav,int l,int t,int r,int b){
        FrameLayout.LayoutParams p=new FrameLayout.LayoutParams(w,h); p.gravity=grav; p.setMargins(l,t,r,b); return p;
    }
    private void buildHud(){
        hud=new FrameLayout(this); hud.setVisibility(View.GONE);
        // 0.9.9: minimap + big map removed (more view area). MinimapView class kept dormant.
        hudHp=mkText("",13,Color.WHITE); hudHp.setBackground(glass(60,100)); hudHp.setPadding(14,8,14,8);
        iconLeft(hudHp,Icons.status("heart",36),8);
        hud.addView(hudHp,lp(-2,-2,Gravity.LEFT|Gravity.BOTTOM,14,0,0,190));
        hudInfo=mkText("",13,Color.WHITE); hudInfo.setBackground(glass(60,100)); hudInfo.setPadding(14,8,14,8);
        hud.addView(hudInfo,lp(-2,-2,Gravity.TOP|Gravity.RIGHT,0,14,14,0));
        hudWeapon=mkText("",14,Color.rgb(255,233,168)); hudWeapon.setBackground(glass(60,100)); hudWeapon.setPadding(16,8,16,8); hudWeapon.setGravity(Gravity.CENTER);
        hud.addView(hudWeapon,lp(-2,-2,Gravity.BOTTOM|Gravity.CENTER_HORIZONTAL,0,0,0,64)); // 0.9.9 above hotbar
        hudPrompt=mkText("",14,Color.WHITE); hudPrompt.setBackground(glass(70,120)); hudPrompt.setPadding(16,8,16,8);
        hud.addView(hudPrompt,lp(-2,-2,Gravity.BOTTOM|Gravity.CENTER_HORIZONTAL,0,0,0,120));
        hudMission=mkText("",13,Color.rgb(255,233,168)); hudMission.setBackground(glass(60,100)); hudMission.setPadding(14,8,14,8);
        hud.addView(hudMission,lp(-2,-2,Gravity.TOP|Gravity.CENTER_HORIZONTAL,0,14,0,0));
        hudStars=mkText("",18,Color.rgb(255,210,60)); hudStars.setPadding(8,4,8,4);
        hud.addView(hudStars,lp(-2,-2,Gravity.TOP|Gravity.RIGHT,0,70,18,0));
        hudSpeed=mkText("",16,Color.WHITE); hudSpeed.setBackground(glass(60,100)); hudSpeed.setPadding(14,8,14,8);
        hud.addView(hudSpeed,lp(-2,-2,Gravity.BOTTOM|Gravity.RIGHT,0,0,18,170));
        // 0.8: status chips with drawn icons (bleed drop / fracture bone / pain pill)
        hudStatusRow=new LinearLayout(this); hudStatusRow.setOrientation(LinearLayout.HORIZONTAL);
        chipBleed=statusChip("drop","出血",Color.rgb(255,150,150));
        chipFracture=statusChip("bone","骨折",Color.rgb(255,200,150));
        chipPain=statusChip("pill","疼痛",Color.rgb(210,180,255));
        hudStatusRow.addView(chipBleed); hudStatusRow.addView(chipFracture); hudStatusRow.addView(chipPain);
        hud.addView(hudStatusRow,lp(-2,-2,Gravity.LEFT|Gravity.BOTTOM,14,0,0,150));
        hudClock=mkText("",13,Color.WHITE); hudClock.setBackground(glass(60,100)); hudClock.setPadding(12,6,12,6);
        // 0.9.5: clock moved under the minimap (was top-centre at y=58, where
        // it overlapped the 暂停/背包 buttons in the device screenshot).
        hud.addView(hudClock,lp(-2,-2,Gravity.TOP|Gravity.LEFT,14,14,0,0));
        hudScore=mkText("",14,Color.WHITE); hudScore.setBackground(glass(60,100)); hudScore.setPadding(14,8,14,8);
        hud.addView(hudScore,lp(-2,-2,Gravity.TOP|Gravity.CENTER_HORIZONTAL,0,88,0,0)); // 0.9.8 arena score
        hudWp=mkText("",13,Color.rgb(120,230,255)); hudWp.setBackground(glass(60,100)); hudWp.setPadding(12,6,12,6);
        hudWp.setVisibility(View.GONE);
        hud.addView(hudWp,lp(-2,-2,Gravity.TOP|Gravity.LEFT,14,52,0,0));
        hudFps=mkText("",12,Color.rgb(160,255,160));
        hud.addView(hudFps,lp(-2,-2,Gravity.TOP|Gravity.LEFT,150,16,0,0));
        hudTouch=mkText("",12,Color.rgb(255,255,160)); hudTouch.setBackground(glass(80,140)); hudTouch.setPadding(10,6,10,6);
        hudTouch.setVisibility(View.GONE);
        hud.addView(hudTouch,lp(-2,-2,Gravity.TOP|Gravity.LEFT,150,44,0,0)); // 0.9.4 touch debug readout
        joystick=new JoystickView(this);
        int joyPx=(int)dp(72);
        hud.addView(joystick,lp(joyPx,joyPx,Gravity.LEFT|Gravity.BOTTOM,24,0,0,24));
        // 0.7: sizes are dp now (old px values rendered ~58px = 22dp circles, labels truncated
        // to a single character in the screenshot). Min 54dp, fire 76dp, full 2-char labels.
        // 0.9.9: square compact icon buttons (no Chinese text on buttons;
        // long-press shows the name). Removed: 手机 (phone gone), 趴下/探头
        // (useless for now; swim uses jump in water). Sizes reduced for view area.
        addTouchBtn("btnFire","开火",64,Color.argb(90,200,60,60));
        addTouchBtn("btnAds","开镜",52,0);
        addTouchBtn("btnJump","跳跃",52,0);
        addTouchBtn("btnDoor","开门",52,Color.argb(90,60,170,110));
        addTouchBtn("btnCar","上车",52,Color.argb(90,70,110,200));
        addTouchBtn("btnLoot","搜刮",48,0);
        addTouchBtn("btnReload","换弹",48,0);
        addTouchBtn("btnSwap","切枪",48,0);
        addTouchBtn("btnMed","医疗",48,0);
        addTouchBtn("btnView","视角",48,0);
        addTouchBtn("btnCrouch","下蹲",48,0);
        addTouchBtn("btnBag","背包",48,0);
        addTouchBtn("btnPlace","放置",48,0);
        addTouchBtn("btnDig","挖掘",48,0);
        addTouchBtn("btnPause","暂停",44,0);
        addTouchBtn("btnSettings","设置",48,Color.argb(100,90,90,160));
        addTouchBtn("btnHorn","喇叭",50,0);
        addTouchBtn("btnGas","油门",64,Color.argb(90,60,170,110));
        addTouchBtn("btnBrake","刹车",56,Color.argb(90,200,60,60));
        addTouchBtn("btnReverse","倒车",56,Color.argb(90,200,140,40));
        addTouchBtn("btnLeft","左转",56,0);
        addTouchBtn("btnRight","右转",56,0);
        addTouchBtn("btnHand","手刹",50,0);
        buildHotbar();
        applyLayout();
        root.addView(hud,new FrameLayout.LayoutParams(-1,-1));
    }
    private void addTouchBtn(final String id,String label,int sizeDp,int bgColor){
        int size=(int)dp(sizeDp);
        // 0.9.9: SQUARE buttons (small corner radius) with self-drawn icons,
        // no Chinese text on the button face; long-press shows the name.
        Button b=mkBtn("",14);
        b.setContentDescription(label);
        String iconKey=id.replace("btn","").toLowerCase();
        android.graphics.Bitmap ic=Icons.button(iconKey,(int)dp(30));
        android.graphics.drawable.BitmapDrawable bd=new android.graphics.drawable.BitmapDrawable(getResources(),ic);
        b.setCompoundDrawablesWithIntrinsicBounds(null,bd,null,null);
        b.setPadding(0,(int)dp(4),0,0);
        b.setOnLongClickListener(new View.OnLongClickListener(){ public boolean onLongClick(View v){ toast(label); return true; } });
        int rad=(int)dp(8);
        if(bgColor!=0){
            GradientDrawable body=new GradientDrawable(GradientDrawable.Orientation.TOP_BOTTOM,
                new int[]{bgColor, bgColor}); body.setCornerRadius(rad);
            GradientDrawable rim=new GradientDrawable(); rim.setColor(Color.TRANSPARENT);
            rim.setCornerRadius(rad); rim.setStroke(2,Color.argb(200,255,255,255));
            GradientDrawable spec=new GradientDrawable(GradientDrawable.Orientation.TOP_BOTTOM,
                new int[]{Color.argb(120,255,255,255),Color.argb(0,255,255,255)}); spec.setCornerRadius(rad);
            android.graphics.drawable.LayerDrawable l=new android.graphics.drawable.LayerDrawable(
                new android.graphics.drawable.Drawable[]{body,spec,rim});
            l.setLayerInset(1,3,3,3,rad);
            StateListDrawable st=new StateListDrawable();
            st.addState(new int[]{android.R.attr.state_pressed},liquidGlass(150,rad));
            st.addState(new int[]{},l); b.setBackground(st);
        }
        else b.setBackground(liquidBtnBg(rad));
        b.setTag(id);
        b.setOnTouchListener(new View.OnTouchListener(){
            public boolean onTouch(View v,MotionEvent e){
                // 0.9.3: accept POINTER_DOWN/UP too so a button pressed while
                // joystick+look fingers are already down still registers.
                boolean down=e.getActionMasked()==MotionEvent.ACTION_DOWN||e.getActionMasked()==MotionEvent.ACTION_POINTER_DOWN;
                boolean up=e.getActionMasked()==MotionEvent.ACTION_UP||e.getActionMasked()==MotionEvent.ACTION_POINTER_UP||e.getActionMasked()==MotionEvent.ACTION_CANCEL;
                if(!down&&!up) return true;
                v.setScaleX(down?0.93f:1.0f); v.setScaleY(down?0.93f:1.0f); // 0.9.5 liquid-glass press feel
                if(id.equals("btnFire")) NativeBridge.nativeSetBtn("fire",down);
                else if(id.equals("btnGas")) NativeBridge.nativeSetBtn("gas",down);
                else if(id.equals("btnBrake")||id.equals("btnReverse")) NativeBridge.nativeSetBtn("brake",down);
                else if(id.equals("btnLeft")) NativeBridge.nativeSetBtn("left",down);
                else if(id.equals("btnRight")) NativeBridge.nativeSetBtn("right",down);
                else if(id.equals("btnHand")) NativeBridge.nativeSetBtn("hand",down);
                else if(id.equals("btnHorn")&&down) NativeBridge.nativeSetBtn("horn",true);
                else if(id.equals("btnJump")) NativeBridge.nativeSetBtn("jump",down);
                else if(id.equals("btnCrouch")) NativeBridge.nativeSetBtn("crouch",down);
                // 0.9.9: prone/lean/phone buttons removed (native paths dormant)
                else if(down){
                    if(id.equals("btnAds")) NativeBridge.nativeSetBtn("ads",true);
                    else if(id.equals("btnDoor")) NativeBridge.nativeAction("door");
                    else if(id.equals("btnCar")) NativeBridge.nativeAction("car");
                    else if(id.equals("btnLoot")) NativeBridge.nativeAction("loot");
                    else if(id.equals("btnReload")) NativeBridge.nativeAction("reload");
                    else if(id.equals("btnSwap")) NativeBridge.nativeAction("swap");
                    else if(id.equals("btnMed")) NativeBridge.nativeAction("med");
                    else if(id.equals("btnView")){ NativeBridge.nativeAction("view"); save.firstPerson=!save.firstPerson; save.save(); toast(save.firstPerson?"第一人称":"第三人称"); }
                    else if(id.equals("btnBag")) showBag();
                    else if(id.equals("btnPlace")) NativeBridge.nativeAction("placeBlock");
                    else if(id.equals("btnDig")) NativeBridge.nativeAction("digBlock");
                    else if(id.equals("btnPause")) pauseGame();
                    else if(id.equals("btnSettings")){ settingsFromGame=true; paused=true; showSettings(); }
                }
                return true;
            }
        });
        touchBtns.put(id,b);
        hud.addView(b,lp(size,size,Gravity.TOP|Gravity.LEFT,0,0,0,0));
    }
    // 0.9.9 Minecraft-style hotbar: 9 square slots at bottom centre, tap to
    // select the block to place; counts from native state (creative = ∞).
    private void buildHotbar(){
        hotbar=new LinearLayout(this); hotbar.setOrientation(LinearLayout.HORIZONTAL);
        hotbar.setBackground(glass(60,120)); hotbar.setPadding(4,4,4,4);
        int sz=(int)dp(44);
        for(int i=0;i<9;i++){
            final int idx=i;
            Button b=new Button(this); b.setText(HOT_NAMES[i]); b.setTextSize(11); b.setTextColor(Color.WHITE);
            b.setTypeface(android.graphics.Typeface.DEFAULT_BOLD); b.setShadowLayer(3,0,1,Color.BLACK);
            b.setMinWidth(0); b.setMinHeight(0); b.setMinimumWidth(0); b.setMinimumHeight(0);
            b.setPadding(1,1,1,1); b.setAllCaps(false);
            b.setOnClickListener(new View.OnClickListener(){ public void onClick(View v){
                NativeBridge.nativeAction("selBlock"+HOT_IDS[idx]); updateHotbar(); } });
            b.setOnLongClickListener(new View.OnLongClickListener(){ public boolean onLongClick(View v){ toast(HOT_NAMES[idx]); return true; } });
            LinearLayout.LayoutParams pp=new LinearLayout.LayoutParams(sz,sz); pp.setMargins(2,0,2,0);
            hotbar.addView(b,pp); hotSlots[i]=b;
        }
        hud.addView(hotbar,lp(-2,-2,Gravity.BOTTOM|Gravity.CENTER_HORIZONTAL,0,0,0,8));
        updateHotbar();
    }
    private void updateHotbar(){
        if(hotbar==null) return;
        int sel=lastState!=null?lastState.optInt("selBlock",7):7;
        boolean creative=lastState!=null&&lastState.optInt("gameMode",0)==1;
        JSONArray inv=lastState!=null?lastState.optJSONArray("blockInv"):null;
        for(int i=0;i<9;i++){
            Button b=hotSlots[i]; if(b==null) continue;
            int cnt=inv!=null?inv.optInt(HOT_IDS[i],0):0;
            b.setText(HOT_NAMES[i]+"\n"+(creative?"∞":String.valueOf(cnt)));
            boolean on=HOT_IDS[i]==sel;
            GradientDrawable g=new GradientDrawable();
            g.setCornerRadius(dp(6));
            g.setColor(on?Color.argb(170,255,209,102):Color.argb(90,30,34,44));
            g.setStroke(on?3:1,on?Color.WHITE:Color.argb(120,255,255,255));
            b.setBackground(g);
            b.setTextColor(on?Color.BLACK:Color.WHITE);
        }
    }
    private JSONObject defaultLayout(){
        try{
            JSONObject o=new JSONObject();
            // 0.9.4: full re-spread (device screenshots showed top-centre
            // 设置/暂停/背包/航点 overlapping and right-side crowding; btnPhone
            // at (58,26) sat under btnBag (54,14) — "手机拿不出来").
            // Grid: columns x=66/78/90, rows y=88/70/52/34/16 on the right;
            // top row y=8 spaced 8% apart; nothing overlaps at 2340x1080.
            putL(o,"joy",10,78,1,1);
            putL(o,"btnFire",90,70,1,1); putL(o,"btnAds",78,70,1,1); putL(o,"btnJump",90,88,1,1);
            putL(o,"btnCrouch",78,88,1,1);
            putL(o,"btnLoot",78,52,1,1); putL(o,"btnReload",90,52,1,1);
            putL(o,"btnDoor",66,34,1,1); putL(o,"btnMed",78,34,1,1); putL(o,"btnSwap",90,34,1,1);
            putL(o,"btnView",66,16,1,1); putL(o,"btnCar",90,16,1,1);
            putL(o,"btnSettings",36,8,1,1); putL(o,"btnPause",44,8,1,1); putL(o,"btnBag",56,8,1,1);
            putL(o,"btnPlace",10,52,1,1); putL(o,"btnDig",10,36,1,1); // 0.9.8 搭方块 buttons
            putL(o,"btnGas",90,74,1,1); putL(o,"btnBrake",78,78,1,1); putL(o,"btnReverse",78,58,1,1);
            putL(o,"btnLeft",12,78,1,1); putL(o,"btnRight",24,78,1,1); putL(o,"btnHand",90,54,1,1); putL(o,"btnHorn",78,40,1,1);
            return o;
        }catch(Exception e){ return new JSONObject(); }
    }
    private void putL(JSONObject o,String k,double x,double y,double s,double op)throws Exception{
        JSONObject v=new JSONObject(); v.put("x",x); v.put("y",y); v.put("scale",s); v.put("opacity",op); o.put(k,v);
    }
    private JSONObject getLayout(){
        if(layoutObj!=null) return layoutObj;
        try{ if(save.buttonLayoutJson!=null&&save.buttonLayoutJson.length()>2) layoutObj=new JSONObject(save.buttonLayoutJson); }catch(Exception ignored){}
        if(layoutObj==null) layoutObj=defaultLayout();
        // 0.9.9 layout migration: phone/prone/lean buttons were removed;
        // strip their keys so old saved layouts stay clean (no dangling refs).
        try{
            boolean stripped=false;
            for(String k:new String[]{"btnPhone","btnProne","btnLeanL","btnLeanR"})
                if(layoutObj.has(k)){ layoutObj.remove(k); stripped=true; }
            if(stripped){ save.buttonLayoutJson=layoutObj.toString(); save.save(); }
        }catch(Exception ignored){}
        // 0.9.4 one-time layout refresh: pre-0.9.4 saved layouts have no
        // crouch/prone/lean keys and the old default overlapped buttons
        // (btnPhone under btnBag = "手机拿不出来"). If the saved layout is
        // the old default (btnPhone at 58,26) replace it wholesale; custom
        // layouts keep their positions and only gain the missing new keys.
        try{
            if(!layoutObj.has("btnCrouch")){
                JSONObject def=defaultLayout();
                JSONObject ph=layoutObj.optJSONObject("btnPhone");
                boolean oldDefault = ph!=null && Math.abs(ph.optDouble("x")-58)<0.6 && Math.abs(ph.optDouble("y")-26)<0.6;
                if(oldDefault){ layoutObj=def; }
                else {
                    java.util.Iterator<String> it=def.keys();
                    while(it.hasNext()){ String k=it.next(); if(!layoutObj.has(k)) layoutObj.put(k,def.get(k)); }
                }
                save.buttonLayoutJson=layoutObj.toString(); save.save();
            }
        }catch(Exception ignored){}
        return layoutObj;
    }
    private void applyLayout(){
        JSONObject L=getLayout();
        int W=getResources().getDisplayMetrics().widthPixels, H=getResources().getDisplayMetrics().heightPixels;
        if(W<=0){ W=2340; H=1080; }
        try{
            JSONObject j=L.optJSONObject("joy");
            if(j!=null){ FrameLayout.LayoutParams p=(FrameLayout.LayoutParams)joystick.getLayoutParams();
                int joyBase=(int)dp(72);
                p.gravity=Gravity.TOP|Gravity.LEFT; p.leftMargin=(int)(j.optDouble("x",12)/100*W)-joyBase/2; p.topMargin=(int)(j.optDouble("y",78)/100*H)-joyBase/2;
                p.width=(int)(joyBase*j.optDouble("scale",1)); p.height=p.width; joystick.setAlpha((float)j.optDouble("opacity",1)); joystick.setLayoutParams(p); }
        }catch(Exception ignored){}
        for(Map.Entry<String,Button> e:touchBtns.entrySet()){
            JSONObject v=L.optJSONObject(e.getKey());
            if(v==null) v=defaultLayout().optJSONObject(e.getKey()); // 0.9.8: new buttons in old saved layouts
            if(v==null) continue;
            Button b=e.getValue();
            int base=b.getLayoutParams()!=null?b.getLayoutParams().width:66; if(base<=0) base=66;
            if(b.getContentDescription()==null) b.setContentDescription(String.valueOf(base));
            int bs=Integer.parseInt(b.getContentDescription().toString());
            int sz=(int)(bs*v.optDouble("scale",1));
            FrameLayout.LayoutParams p=new FrameLayout.LayoutParams(sz,sz);
            p.gravity=Gravity.TOP|Gravity.LEFT;
            p.leftMargin=(int)(v.optDouble("x",50)/100*W)-sz/2; p.topMargin=(int)(v.optDouble("y",50)/100*H)-sz/2;
            b.setLayoutParams(p); b.setAlpha((float)v.optDouble("opacity",1));
        }
        updateControlVisibility();
    }
    private void updateControlVisibility(){
        boolean driving=lastState!=null&&lastState.optInt("driving",0)==1;
        String[] foot={"btnFire","btnAds","btnJump","btnDoor","btnLoot","btnReload","btnSwap","btnMed","btnView"};
        String[] car={"btnGas","btnBrake","btnReverse","btnLeft","btnRight","btnHand","btnHorn"};
        for(String k:foot){ Button b=touchBtns.get(k); if(b!=null) b.setVisibility(driving?View.GONE:View.VISIBLE); }
        for(String k:car){ Button b=touchBtns.get(k); if(b!=null) b.setVisibility(driving?View.VISIBLE:View.GONE); }
        // 0.9.9: icon buttons carry no text; car button icon is static
        if(joystick!=null) joystick.setVisibility(driving?View.GONE:View.VISIBLE);
        if(hudSpeed!=null) hudSpeed.setVisibility(driving?View.VISIBLE:View.GONE);
    }
    private final Runnable hudLoop=new Runnable(){
        public void run(){
            if(inGame){
                try{
                    String js=NativeBridge.nativeStateJson();
                    if(js!=null&&js.length()>2){
                        lastState=new JSONObject(js);
                        JSONObject s=lastState;
                        boolean creative=s.optInt("gameMode",0)==1;
                        hudHp.setVisibility(creative?View.GONE:View.VISIBLE); // 0.9.9 creative: no health bar
                        hudHp.setText("生命 "+Math.max(0,s.optInt("hp"))+" · 护甲 "+s.optInt("armor")+" · 体力 "+s.optInt("stam")+" · 饥饿 "+Math.round(s.optDouble("hunger",100)));
                        chipBleed.setVisibility(s.optInt("bleed")==1?View.VISIBLE:View.GONE);
                        chipFracture.setVisibility(s.optInt("fracture")==1?View.VISIBLE:View.GONE);
                        chipPain.setVisibility(s.optDouble("pain")>0?View.VISIBLE:View.GONE);
                        hudInfo.setText((creative?"创造模式":"生存模式")+" · 等级 "+s.optInt("xpLevel")+"\n背包 "+s.optInt("bagCells",s.optInt("bagCount"))+"/24格");
                        updateHotbar();
                        if(s.optInt("digFail")==1 && System.currentTimeMillis()-lastDigToastMs>2500){
                            lastDigToastMs=System.currentTimeMillis();
                            toast(creative?"":"挖不动：需要更好的镐（背包里合成/装备工具）或方块不足"); }
                        if(hudScore!=null) hudScore.setText(s.optString("map","中央对掏场")+" · A队 "+s.optInt("scoreA")+" : "+s.optInt("scoreB")+" B队 · 击杀 "+s.optInt("kills")+" · 死亡 "+s.optInt("deaths"));
                        double dt2=s.optDouble("dayTime",10); int hh=(int)dt2, mm=(int)((dt2-hh)*60);
                        hudClock.setText(String.format("%02d:%02d",hh,mm)+(s.optInt("rain")==1?" 🌧":" ☀"));
                        String wid=s.optString("weapon","pistol");
                        if(!wid.equals(lastWid)){ lastWid=wid; iconLeft(hudWeapon,Icons.weapon(wid,72),10); }
                        hudWeapon.setText(weaponName(wid)+"\n"+("knife".equals(wid)?"—":s.optInt("mag")+" / "+s.optInt("reserve"))+(s.optDouble("reload")>0?" 换弹中…":""));
                        hudWeapon.setVisibility(s.optInt("driving")==1?View.GONE:View.VISIBLE);
                        String[] prompts={"","开门","关门","上车","搜刮物资","驾驶中",""};
                        int pc=s.optInt("prompt",0);
                        String pr=(pc>=0&&pc<prompts.length)?prompts[pc]:"";
                        if(s.optInt("driving")==1) pr="驾驶中";
                        hudPrompt.setText(pr); hudPrompt.setVisibility(pr.length()>0?View.VISIBLE:View.GONE);
                        String mt="";
                        String am=s.optString("activeMission","");
                        for(String[] m:MISSIONS) if(m[0].equals(am)) mt="任务："+m[1]+"（奖励 ¥"+m[4]+"）";
                        if("m3".equals(am)) mt+=" · 已搜刮 "+s.optInt("collectCount")+"/3";
                        if("m4".equals(am)||"m7".equals(am)) mt+=" · 剩余 "+Math.round(s.optDouble("missionTimer"))+" 秒";
                        if("m6".equals(am)) mt+=" · 乘客跟随中，带到黄点";
                        hudMission.setText(mt); hudMission.setVisibility(mt.length()>0?View.VISIBLE:View.GONE);
                        StringBuilder stars=new StringBuilder(); for(int i=0;i<5;i++) stars.append(i<s.optInt("wanted")?"★":"☆");
                        hudStars.setText(s.optInt("wanted")>0?stars.toString():"");
                        if(s.optInt("driving")==1) hudSpeed.setText(Math.round(s.optDouble("speed"))+" km/h · 车况 "+Math.round(s.optDouble("carHp",100))+"%");
                        // 0.9.9: shops removed; native shop events ignored
                        lastCrashVol=(float)s.optDouble("crashVol",lastCrashVol);
                        String snd=s.optString("sound",""); if(snd.length()>0) playSound(snd);
                        updateAudio(s); // 0.9.3 ambient/driving loops
                        hudFps.setText(save.showFps?Math.round(s.optDouble("fps"))+" FPS":"");
                        updateControlVisibility();
                    }
                }catch(Exception ignored){}
            }
            ui.postDelayed(this,50);
        }
    };

    // ---------- GTA homepage ----------
    private void buildHome(){
        // 0.8 Vice City style cover: CoverView draws neon sunset + chrome "NOVA CITY" title;
        // menu buttons get drawn icons + neon pressed glow.
        homeScreen=new FrameLayout(this);
        CoverView cover=new CoverView(this);
        homeScreen.addView(cover,new FrameLayout.LayoutParams(-1,-1));
        TextView sub=mkText("NOVA CITY 0.9.9 · 平地测试 · 挖方块、合成、附魔、联机",16,Color.WHITE);
        sub.setTypeface(android.graphics.Typeface.DEFAULT_BOLD); sub.setShadowLayer(10,0,2,Color.BLACK);
        homeScreen.addView(sub,lp(-2,-2,Gravity.TOP|Gravity.LEFT,42,128,0,0));
        homeStats=mkText("",14,Color.WHITE); homeStats.setBackground(glass(80,130)); homeStats.setPadding(18,12,18,12);
        homeScreen.addView(homeStats,lp(430,-2,Gravity.TOP|Gravity.RIGHT,0,24,24,0));
        LinearLayout menu=new LinearLayout(this); menu.setOrientation(LinearLayout.VERTICAL);
        String[][] items={{"开始游戏","start"},{"仓库","warehouse"},{"联机","net"},{"设置","settings"},{"检查更新","update"}}; // 0.9.9: contacts/tasks/market/modding removed (Minecraft pivot)
        for(final String[] it:items){
            Button b=mkBtn(it[0],19); b.setGravity(Gravity.LEFT|Gravity.CENTER_VERTICAL); b.setPadding(24,0,0,0);
            b.setBackground(neonBtnBg());
            iconLeft(b,Icons.menu(it[1],54),14);
            LinearLayout.LayoutParams pp=new LinearLayout.LayoutParams(320,60); pp.setMargins(0,5,0,5); menu.addView(b,pp);
            b.setOnClickListener(new View.OnClickListener(){ public void onClick(View v){ onHomeMenu(it[1]); } });
        }
        homeScreen.addView(menu,lp(340,-2,Gravity.LEFT|Gravity.CENTER_VERTICAL,34,40,0,0));
        TextView ver=mkText("CGTE Engine v"+VERSION+" · JER-AN20 全面屏 · 陀螺仪瞄准 · 第一/第三人称",12,Color.WHITE);
        ver.setShadowLayer(8,0,2,Color.BLACK);
        homeScreen.addView(ver,lp(-2,-2,Gravity.BOTTOM|Gravity.LEFT,36,0,0,16));
        root.addView(homeScreen,new FrameLayout.LayoutParams(-1,-1));
    }
    private void refreshHome(){
        homeStats.setText((save.worldMode==1?"平地测试":"中央对掏场")+" · "+(save.gameMode==1?"创造模式":"生存模式")
            +"\n仓库 "+save.warehouseCells()+"/64 格 · 武器 "+save.ownedWeapons.size()+" 把\n击杀 "+save.statKills+" · 经验等级 "+(int)Math.sqrt(Math.max(0,save.xp)/5.0));
    }
    private void onHomeMenu(String k){
        if(k.equals("start")) enterWorld();
        else if(k.equals("warehouse")) showWarehouse();
        else if(k.equals("contacts")) showContacts();
        else if(k.equals("tasks")) showTasks();
        else if(k.equals("market")) showMarket();
        else if(k.equals("modding")) showModding();
        else if(k.equals("net")) showLan();
        else if(k.equals("settings")) showSettings();
        else if(k.equals("update")) checkUpdate(true);
    }
    private void showHome(){
        inGame=false; paused=true;
        hud.setVisibility(View.GONE); homeScreen.setVisibility(View.VISIBLE);
        subScreen.setVisibility(View.GONE); loadingScreen.setVisibility(View.GONE);
        bagScreen.setVisibility(View.GONE); pauseScreen.setVisibility(View.GONE); layoutScreen.setVisibility(View.GONE);
        refreshHome();
    }
    private void enterWorld(){
        homeScreen.setVisibility(View.GONE); subScreen.setVisibility(View.GONE);
        loadingScreen.setVisibility(View.VISIBLE);
        final String[] tips={"提示：底部物品栏点选方块，按放置键搭、挖掘键拆。","提示：石头和矿石需要镐，背包里可以合成工具。","提示：靠近工作台才能合成高级物品，靠近熔炉才能烧制。","提示：挖矿石和打怪获得经验，靠近附魔台可以附魔。","提示：创造模式无血条、方块无限、可以飞行，在设置里切换。","提示：晚上生存模式会有怪物，饿了吃猪肉牛肉。","提示：设置里可开陀螺仪瞄准，倾斜手机微调准星。","提示：联机在主页「联机」里创建/加入房间（同一WiFi）。"};
        loadTip.setText(tips[(int)(Math.random()*tips.length)]);
        final int[] prog={0};
        final Runnable step=new Runnable(){ public void run(){
            prog[0]+=20; loadBar.setProgress(prog[0]);
            if(prog[0]<100) ui.postDelayed(this,160);
            else {
                loadingScreen.setVisibility(View.GONE);
                gyroBiasX=gyroX; gyroBiasY=gyroY; gyroBiasZ=gyroZ; // 0.9.8 P0: auto-calibrate drift at entry
                pushSaveToNative();
                paused=false; inGame=true;
                hud.setVisibility(View.VISIBLE); applyLayout();
                toast(save.worldMode==1?"欢迎来到平地测试：挖方块、合成、盖房子":"欢迎来到中央对掏场：中间一栋楼，两边对打");
            }
        }};
        loadBar.setProgress(0); ui.postDelayed(step,160);
    }
    private void buildLoading(){
        loadingScreen=new FrameLayout(this);
        loadingScreen.addView(new CoverView(this),new FrameLayout.LayoutParams(-1,-1));
        TextView t=mkText("正在进入中央对掏场…",26,Color.WHITE); t.setShadowLayer(10,0,2,Color.BLACK);
        loadingScreen.addView(t,lp(-2,-2,Gravity.CENTER,0,-60,0,0));
        loadBar=new ProgressBar(this,null,android.R.attr.progressBarStyleHorizontal); loadBar.setMax(100);
        loadingScreen.addView(loadBar,lp(600,24,Gravity.CENTER,0,0,0,0));
        loadTip=mkText("",14,Color.WHITE); loadingScreen.addView(loadTip,lp(-2,-2,Gravity.CENTER,0,50,0,0));
        loadingScreen.setVisibility(View.GONE);
        root.addView(loadingScreen,new FrameLayout.LayoutParams(-1,-1));
    }
    private void pauseGame(){
        if(!inGame) return; paused=true; pauseScreen.setVisibility(View.VISIBLE); pullNativeToSave();
    }
    private void buildPause(){
        pauseScreen=new FrameLayout(this); pauseScreen.setBackgroundColor(Color.argb(160,0,0,0));
        LinearLayout col=new LinearLayout(this); col.setOrientation(LinearLayout.VERTICAL); col.setGravity(Gravity.CENTER);
        TextView t=mkText("已暂停",28,Color.WHITE); col.addView(t);
        Button cont=mkBtn("继续游戏",17); cont.setOnClickListener(new View.OnClickListener(){ public void onClick(View v){ pauseScreen.setVisibility(View.GONE); paused=false; } });
        Button setBtn=mkBtn("设置",17); setBtn.setOnClickListener(new View.OnClickListener(){ public void onClick(View v){ pauseScreen.setVisibility(View.GONE); settingsFromGame=true; showSettings(); } });
        Button home=mkBtn("保存并回主页",17); home.setOnClickListener(new View.OnClickListener(){ public void onClick(View v){ pullNativeToSave(); pauseScreen.setVisibility(View.GONE); showHome(); } });
        Button resetPos=mkBtn("重置位置（脱困）",17); resetPos.setOnClickListener(new View.OnClickListener(){ public void onClick(View v){
            try{ NativeBridge.nativeAction("resetPos"); }catch(Exception ignored){}
            pauseScreen.setVisibility(View.GONE); paused=false; toast("已回到出生点（主路）"); } });
        LinearLayout.LayoutParams p=new LinearLayout.LayoutParams(320,60); p.setMargins(0,8,0,8);
        col.addView(cont,p); col.addView(setBtn,p); col.addView(resetPos,p); col.addView(home,p);
        pauseScreen.addView(col,lp(-2,-2,Gravity.CENTER,0,0,0,0));
        pauseScreen.setVisibility(View.GONE);
        root.addView(pauseScreen,new FrameLayout.LayoutParams(-1,-1));
    }

    // ---------- sub screens ----------
    private void buildSub(){
        subScreen=new FrameLayout(this);
        GradientDrawable bg=new GradientDrawable(GradientDrawable.Orientation.TOP_BOTTOM,new int[]{Color.rgb(22,28,38),Color.rgb(12,14,20)});
        subScreen.setBackground(bg);
        subTitle=mkText("",24,Color.rgb(255,233,168));
        subScreen.addView(subTitle,lp(-2,-2,Gravity.TOP|Gravity.LEFT,28,18,0,0));
        Button back=mkBtn("返回",15);
        back.setOnClickListener(new View.OnClickListener(){ public void onClick(View v){
            if(settingsFromGame&&inGame){ settingsFromGame=false; subScreen.setVisibility(View.GONE); paused=false; }
            else if(inGame&&paused){ subScreen.setVisibility(View.GONE); paused=false; }
            else showHome(); } });
        subScreen.addView(back,lp(170,54,Gravity.TOP|Gravity.RIGHT,0,14,20,0));
        ScrollView sv=new ScrollView(this);
        subBody=new LinearLayout(this); subBody.setOrientation(LinearLayout.VERTICAL); subBody.setPadding(24,10,24,24);
        sv.addView(subBody);
        subScreen.addView(sv,lp(-1,-1,Gravity.TOP,0,80,0,0));
        subScreen.setVisibility(View.GONE);
        root.addView(subScreen,new FrameLayout.LayoutParams(-1,-1));
    }
    private void openSub(String title){ homeScreen.setVisibility(View.GONE); subScreen.setVisibility(View.VISIBLE); subTitle.setText(title); subBody.removeAllViews(); }
    private TextView rowText(String t){ TextView v=mkText(t,15,Color.WHITE); v.setPadding(6,8,6,8); return v; }
    private Button rowBtn(String t){ Button b=mkBtn(t,14); LinearLayout.LayoutParams p=new LinearLayout.LayoutParams(-2,50); p.setMargins(6,4,6,4); b.setLayoutParams(p); return b; }

    private GridLayout buildGrid(java.util.List<SaveManager.Item> items,int cols,int rows,final boolean warehouse){
        GridLayout gl=new GridLayout(this); gl.setColumnCount(cols); gl.setRowCount(rows);
        for(int r=0;r<rows;r++) for(int c=0;c<cols;c++){
            View cell=new View(this); GradientDrawable d=new GradientDrawable(GradientDrawable.Orientation.TOP_BOTTOM,
                new int[]{Color.argb(58,210,226,245),Color.argb(30,90,115,150)}); d.setCornerRadius(12);
            d.setStroke(1,Color.argb(120,255,255,255)); cell.setBackground(d); // 0.9.5 glass cell
            GridLayout.LayoutParams p=new GridLayout.LayoutParams(GridLayout.spec(r),GridLayout.spec(c));
            p.width=86; p.height=86; p.setMargins(3,3,3,3); gl.addView(cell,p);
        }
        boolean[][] occ=new boolean[rows][cols];
        final int[] colors={Color.rgb(232,232,232),Color.rgb(95,211,95),Color.rgb(77,163,255),Color.rgb(176,107,255),Color.rgb(255,207,63)};
        for(int idx=0;idx<items.size();idx++){
            final SaveManager.Item it=items.get(idx); final int fi=idx;
            int gw=Math.min(it.gw,cols), gh=Math.min(it.gh,rows); int fx=-1,fy=-1;
            outer: for(int y=0;y<=rows-gh;y++) for(int x=0;x<=cols-gw;x++){
                boolean ok=true; for(int yy=0;yy<gh;yy++) for(int xx=0;xx<gw;xx++) if(occ[y+yy][x+xx]) ok=false;
                if(ok){ fx=x; fy=y; break outer; }
            }
            if(fx<0) continue;
            for(int yy=0;yy<gh;yy++) for(int xx=0;xx<gw;xx++) occ[fy+yy][fx+xx]=true;
            // 0.8: cell = drawn item icon + name + value (was emoji text)
            LinearLayout cell=new LinearLayout(this); cell.setOrientation(LinearLayout.VERTICAL);
            cell.setGravity(Gravity.CENTER);
            ImageView iv=new ImageView(this); iv.setImageBitmap(Icons.item(it.name,it.rarity,64));
            cell.addView(iv,new LinearLayout.LayoutParams(64,64));
            TextView nm=new TextView(this); nm.setText(it.name); nm.setTextSize(10); nm.setTextColor(Color.WHITE); nm.setGravity(Gravity.CENTER);
            cell.addView(nm);
            // 0.9.9: money removed — no value label
            GradientDrawable d=new GradientDrawable(); d.setColor(Color.argb(70,255,255,255)); d.setCornerRadius(12);
            d.setStroke(3,colors[Math.max(0,Math.min(4,it.rarity))]); cell.setBackground(d);
            GridLayout.LayoutParams p=new GridLayout.LayoutParams(GridLayout.spec(fy,gh),GridLayout.spec(fx,gw));
            p.width=86*gw+6*(gw-1); p.height=86*gh+6*(gh-1); p.setMargins(3,3,3,3);
            cell.setOnClickListener(new View.OnClickListener(){ public void onClick(View v){ showItemDialog(it,fi,warehouse); } });
            gl.addView(cell,p);
        }
        return gl;
    }
    private void showItemDialog(final SaveManager.Item it,final int idx,final boolean warehouse){
        String[] rar={"普通","优秀","稀有","史诗","传说"};
        AlertDialog.Builder b=new AlertDialog.Builder(this);
        b.setIcon(new BitmapDrawable(getResources(),Icons.item(it.name,it.rarity,72)));
        b.setTitle(it.name+"（"+rar[Math.max(0,Math.min(4,it.rarity))]+"）");
        b.setMessage("重量 "+it.w+"kg · 占格 "+it.gw+"×"+it.gh);
        if(warehouse){
            b.setNeutralButton("丢弃",new android.content.DialogInterface.OnClickListener(){ public void onClick(android.content.DialogInterface d,int w){
                save.warehouse.remove(idx); save.save();
                // 0.9.3: in-game discard tosses the item onto the ground (arc anim, pickup-able)
                if(inGame&&NativeBridge.LOADED){
                    try{ NativeBridge.nativeDiscard(it.toJson().toString()); }catch(Exception ignored){}
                    toast("已丢出："+it.name+"（地上可捡回）");
                    if(bagScreen.getVisibility()==View.VISIBLE){ bagScreen.setVisibility(View.GONE); paused=false; }
                } else showWarehouse();
            } });
        }
        b.setNegativeButton("关闭",null); b.show();
    }
    private void showWarehouse(){
        openSub("仓库");
        subBody.addView(rowText("容量 "+save.warehouseCells()+"/64 格 · 武器在下面点「装备」换上（创造模式全部可用）"));
        LinearLayout btns=new LinearLayout(this);
        Button s1=rowBtn("排序"); s1.setOnClickListener(new View.OnClickListener(){ public void onClick(View v){
            java.util.Collections.sort(save.warehouse,new java.util.Comparator<SaveManager.Item>(){ public int compare(SaveManager.Item a,SaveManager.Item b){ return b.value-a.value; } });
            save.save(); showWarehouse(); } });
        Button s2=rowBtn("清理白色杂物"); s2.setOnClickListener(new View.OnClickListener(){ public void onClick(View v){
            java.util.Iterator<SaveManager.Item> it=save.warehouse.iterator();
            while(it.hasNext()){ SaveManager.Item i=it.next(); if(i.rarity==0) it.remove(); }
            save.save(); showWarehouse(); } });
        Button s3=rowBtn("清空仓库"); s3.setOnClickListener(new View.OnClickListener(){ public void onClick(View v){
            save.warehouse.clear(); save.save(); showWarehouse(); } });
        btns.addView(s1); btns.addView(s2); btns.addView(s3); subBody.addView(btns);
        // 0.9.8: owned weapons with 装备 buttons (buy -> warehouse -> equip here)
        subBody.addView(rowText("我的武器（点「装备」换成主武器，进游戏按切枪切换）："));
        for(final String wid: new java.util.ArrayList<>(save.ownedWeapons)){
            LinearLayout row=new LinearLayout(this);
            boolean eq=wid.equals(save.equippedPrimary);
            row.addView(rowText(weaponName(wid)+(eq?"（已装备）":"")));
            Button eb=rowBtn(eq?"已装备":"装备"); eb.setEnabled(!eq);
            eb.setOnClickListener(new View.OnClickListener(){ public void onClick(View v){ equipWeapon(wid); } });
            row.addView(eb); subBody.addView(row);
        }
        subBody.addView(buildGrid(save.warehouse,8,8,true));
        subBody.addView(rowText("点物品查看详情/丢弃。白色普通 · 绿色优秀 · 蓝色稀有 · 紫色史诗 · 金色传说"));
    }
    // 0.9.8: bought weapons go to the WAREHOUSE (ownedWeapons); the user
    // equips them manually in the warehouse screen. No auto-equip on buy.
    private void buyWeapon(String wid,double disc){
        long p=Math.round(weaponPrice(wid)*disc);
        if(save.currency<p){ toast("科恩币不足"); return; }
        save.currency-=p; if(!save.ownedWeapons.contains(wid)) save.ownedWeapons.add(wid);
        save.save(); pushSaveToNative();
        toast("已买入 "+weaponName(wid)+"，已放入仓库（去仓库点「装备」换上）");
    }
    // 0.9.9 LAN multiplayer （局域网联机）: UDP host-relayed, same WiFi, no server.
    private void showLan(){
        openSub("局域网联机");
        subBody.addView(rowText("两台手机连同一个WiFi即可联机（最多8人）。一方创建房间，另一方加入。"));
        subBody.addView(rowText("你的名字："));
        final EditText nameEt=new EditText(this); nameEt.setText(save.playerName); nameEt.setTextColor(Color.WHITE); subBody.addView(nameEt);
        final TextView status=rowText("状态："+(NativeBridge.LOADED?NativeBridge.nativeNetStatus():"未联机"));
        final Runnable[] refresher=new Runnable[1];
        refresher[0]=new Runnable(){ public void run(){
            if(subScreen.getVisibility()==View.VISIBLE && "局域网联机".equals(subTitle.getText().toString())){
                String st=NativeBridge.LOADED?NativeBridge.nativeNetStatus():"";
                StringBuilder sb=new StringBuilder("状态："+st);
                if(lastState!=null&&lastState.optInt("netActive")==1){
                    sb.append("\n比分 A队 ").append(lastState.optInt("scoreA")).append(" : ").append(lastState.optInt("scoreB")).append(" B队");
                    JSONArray ps=lastState.optJSONArray("netPlayers");
                    if(ps!=null){ sb.append("\n玩家："); for(int i=0;i<ps.length();i++){ JSONObject pp=ps.optJSONObject(i);
                        if(pp!=null) sb.append("\n· ").append(pp.optString("name")).append(pp.optInt("team")==0?"（A队）":"（B队）")
                            .append(" 生命").append(pp.optInt("hp")).append(pp.optInt("dead")==1?" 已倒下":""); } }
                }
                status.setText(sb.toString());
                ui.postDelayed(refresher[0],1000);
            } } };
        LinearLayout row1=new LinearLayout(this);
        Button hostBtn=rowBtn("创建房间");
        hostBtn.setOnClickListener(new View.OnClickListener(){ public void onClick(View v){
            save.playerName=nameEt.getText().toString().trim(); if(save.playerName.isEmpty()) save.playerName="房主"; save.save();
            new Thread(new Runnable(){ public void run(){
                final boolean ok=NativeBridge.LOADED&&NativeBridge.nativeNetHost(save.playerName);
                ui.post(new Runnable(){ public void run(){ toast(ok?"房间已创建，让朋友点「加入房间」搜索":"创建失败：端口被占用"); } });
            }}).start(); } });
        Button leaveBtn=rowBtn("退出联机");
        leaveBtn.setOnClickListener(new View.OnClickListener(){ public void onClick(View v){
            if(NativeBridge.LOADED) NativeBridge.nativeNetLeave(); toast("已退出联机"); } });
        row1.addView(hostBtn); row1.addView(leaveBtn); subBody.addView(row1);
        subBody.addView(rowText("加入房间（自动搜索同一WiFi的房间）："));
        final LinearLayout found=new LinearLayout(this); found.setOrientation(LinearLayout.VERTICAL); subBody.addView(found);
        Button searchBtn=rowBtn("搜索房间");
        searchBtn.setOnClickListener(new View.OnClickListener(){ public void onClick(View v){
            save.playerName=nameEt.getText().toString().trim(); if(save.playerName.isEmpty()) save.playerName="玩家"; save.save();
            found.removeAllViews(); found.addView(rowText("搜索中…"));
            new Thread(new Runnable(){ public void run(){
                final String res=NativeBridge.LOADED?NativeBridge.nativeNetDiscover():"";
                ui.post(new Runnable(){ public void run(){
                    found.removeAllViews();
                    if(res==null||res.trim().isEmpty()){ found.addView(rowText("没找到房间：确认双方同一WiFi、房主已创建房间，或用下面手动输入IP。")); return; }
                    for(String line: res.trim().split("\n")){
                        String[] f=line.split("\\|"); if(f.length<3) continue;
                        final String ip=f[1];
                        Button b=rowBtn(f[0]+" · "+ip+" · "+f[2]+"人");
                        b.setOnClickListener(new View.OnClickListener(){ public void onClick(View v){ joinLan(ip); } });
                        found.addView(b);
                    }
                }});
            }}).start(); } });
        subBody.addView(searchBtn);
        subBody.addView(rowText("手动输入房主IP（搜索不到时用）："));
        final EditText ipEt=new EditText(this); ipEt.setHint("例如 192.168.1.5"); ipEt.setTextColor(Color.WHITE); subBody.addView(ipEt);
        Button joinBtn=rowBtn("加入");
        joinBtn.setOnClickListener(new View.OnClickListener(){ public void onClick(View v){
            save.playerName=nameEt.getText().toString().trim(); if(save.playerName.isEmpty()) save.playerName="玩家"; save.save();
            joinLan(ipEt.getText().toString().trim()); } });
        subBody.addView(joinBtn);
        String myIp=NativeBridge.LOADED?NativeBridge.nativeNetLocalIp():"";
        subBody.addView(rowText("本机IP："+(myIp==null||myIp.isEmpty()?"（未连WiFi）":myIp)+" · 端口 29199（发现 29198）"));
        subBody.addView(rowText("说明：房主判定生命和比分；方块修改暂不同步（各自世界）。版本不一致会拒绝加入。"));
        subBody.addView(status);
        ui.postDelayed(refresher[0],500);
    }
    private void joinLan(final String ip){
        if(ip==null||ip.isEmpty()){ toast("先输入房主IP"); return; }
        toast("加入中…");
        new Thread(new Runnable(){ public void run(){
            final boolean ok=NativeBridge.LOADED&&NativeBridge.nativeNetJoin(ip,save.playerName);
            final String st=NativeBridge.LOADED?NativeBridge.nativeNetStatus():"";
            ui.post(new Runnable(){ public void run(){ toast(ok?"已加入房间":("加入失败："+st)); } });
        }}).start();
    }
    // 0.9.8: warehouse weapon equip - sets the primary slot via equippedPrimary
    private void equipWeapon(String wid){
        save.equippedPrimary=wid; save.save(); pushSaveToNative();
        toast("已装备 "+weaponName(wid)+"（主武器）"); showWarehouse();
    }
    private void buyMed(String k,double disc){
        int base=k.equals("bandage")?400:k.equals("painkiller")?600:k.equals("surgery")?1800:1200;
        long p=Math.round(base*disc);
        if(save.currency<p){ toast("科恩币不足"); return; }
        save.currency-=p; save.meds.put(k,save.meds.getOrDefault(k,0)+1); save.save();
    }
    private void showContacts(){
        openSub("联络人");
        subBody.addView(rowText("军火商 · 迪克文森（武器 9 折）"));
        for(final String wid:new String[]{"akm","mp5","s12k"}){
            LinearLayout row=new LinearLayout(this);
            row.addView(rowIcon(Icons.weapon(wid,56),56));
            row.addView(rowText(weaponName(wid)+" ¥"+Math.round(weaponPrice(wid)*0.9)));
            Button b=rowBtn(save.ownedWeapons.contains(wid)?"已拥有":"购买");
            b.setEnabled(!save.ownedWeapons.contains(wid));
            b.setOnClickListener(new View.OnClickListener(){ public void onClick(View v){ buyWeapon(wid,0.9); showContacts(); } });
            row.addView(b); subBody.addView(row);
        }
        subBody.addView(rowText("医生 · 艾薇塔（药品 8 折）"));
        String[][] meds={{"bandage","绷带 止血","400"},{"painkiller","止痛药","600"},{"surgery","手术包 治骨折","1800"},{"medkit","医疗包 回50","1200"}};
        for(final String[] m:meds){
            LinearLayout row=new LinearLayout(this);
            row.addView(rowIcon(Icons.item(m[1],1,56),56));
            row.addView(rowText(m[1]+" ¥"+Math.round(Integer.parseInt(m[2])*0.8)+" · 已存 "+save.meds.getOrDefault(m[0],0)));
            Button b=rowBtn("购买"); b.setOnClickListener(new View.OnClickListener(){ public void onClick(View v){ buyMed(m[0],0.8); showContacts(); } });
            row.addView(b); subBody.addView(row);
        }
        subBody.addView(rowText("修车铺 · 老周（买车 / 清通缉）"));
        String[][] cars={{"sedan","轿车","15000"},{"pickup","皮卡","22000"},{"taxi","出租车","18000"},{"suv","SUV","26000"}};
        for(final String[] c:cars){
            LinearLayout row=new LinearLayout(this);
            row.addView(rowIcon(Icons.menu("car",56),56));
            row.addView(rowText(c[1]+" ¥"+c[2]+(save.ownedVehicles.contains(c[0])?" · 已拥有":"")));
            Button b=rowBtn(save.ownedVehicles.contains(c[0])?"已拥有":"购买");
            b.setEnabled(!save.ownedVehicles.contains(c[0]));
            b.setOnClickListener(new View.OnClickListener(){ public void onClick(View v){
                long price=Long.parseLong(c[2]); if(save.currency<price){ toast("科恩币不足"); return; }
                save.currency-=price; save.ownedVehicles.add(c[0]); save.save(); toast("已买入"+c[1]); showContacts(); } });
            row.addView(b); subBody.addView(row);
        }
        int wantedNow=lastState!=null?lastState.optInt("wanted",save.wanted):save.wanted;
        LinearLayout row=new LinearLayout(this);
        row.addView(rowText("交罚款清通缉星（当前 ★"+wantedNow+"）¥"+(800*Math.max(1,wantedNow))));
        Button b=rowBtn("清除通缉"); b.setOnClickListener(new View.OnClickListener(){ public void onClick(View v){
            int w=lastState!=null?lastState.optInt("wanted",save.wanted):save.wanted;
            int fine=800*Math.max(1,w); if(save.currency<fine){ toast("科恩币不足"); return; }
            save.currency-=fine; save.wanted=0; save.save();
            try{ NativeBridge.nativeApplySave("{\"wanted\":0}"); }catch(Exception ignored){}
            toast("通缉已清除（进游戏后生效）"); showContacts(); } });
        row.addView(b); subBody.addView(row);
    }
    private void showTasks(){
        openSub("任务");
        subBody.addView(rowText("主线任务（黄色光柱标记，小地图黄点）"));
        String active=lastState!=null?lastState.optString("activeMission",save.activeMission):save.activeMission;
        for(final String[] m:MISSIONS){
            boolean done=save.completedMissions.contains(m[0]);
            boolean act=m[0].equals(active);
            LinearLayout row=new LinearLayout(this);
            row.addView(rowText(m[1]+"\n"+m[2]+" · "+m[3]+" · 奖励 ¥"+m[4]+(done?" · ✅已完成":act?" · ▶进行中":"")));
            Button b=rowBtn(done?"已完成":act?"进行中":"接取");
            b.setEnabled(!done&&!act);
            b.setOnClickListener(new View.OnClickListener(){ public void onClick(View v){
                save.activeMission=m[0]; save.save();
                try{ NativeBridge.nativeStartMission(m[0]); }catch(Exception ignored){}
                showTasks(); toast("任务已接取，开始游戏后前往黄色标记"); } });
            row.addView(b); subBody.addView(row);
        }
        subBody.addView(rowText("成就任务"));
        String[][] ach={{"t1","成功撤离1次（旧版成就）","1","5000","extracts"},{"t2","累计击杀3名敌人","3","8000","kills"},{"t3","单局带出价值≥20000","20000","15000","bestHaul"}};
        for(final String[] a:ach){
            int cur=a[4].equals("extracts")?save.statExtracts:a[4].equals("kills")?save.statKills:save.statBestHaul;
            int goal=Integer.parseInt(a[2]); boolean claimed=Boolean.TRUE.equals(save.claimed.get(a[0]));
            LinearLayout row=new LinearLayout(this);
            row.addView(rowText(a[1]+" · 进度 "+Math.min(cur,goal)+"/"+goal+" · 奖励 ¥"+a[3]));
            Button b=rowBtn(claimed?"已领取":"领取"); b.setEnabled(!claimed&&cur>=goal);
            b.setOnClickListener(new View.OnClickListener(){ public void onClick(View v){
                save.currency+=Integer.parseInt(a[3]); save.claimed.put(a[0],true); save.save(); showTasks(); } });
            row.addView(b); subBody.addView(row);
        }
    }
    private void showMarket(){
        openSub("市场");
        subBody.addView(rowText("科恩币 ¥"+save.currency));
        subBody.addView(rowText("武器"));
        for(final String[] w:WEAPONS){
            LinearLayout row=new LinearLayout(this);
            row.addView(rowText(w[1]+" ¥"+w[2]));
            Button b=rowBtn(save.ownedWeapons.contains(w[0])?"已拥有":"购买");
            b.setEnabled(!save.ownedWeapons.contains(w[0]));
            b.setOnClickListener(new View.OnClickListener(){ public void onClick(View v){ buyWeapon(w[0],1.0); showMarket(); } });
            row.addView(b); subBody.addView(row);
        }
        subBody.addView(rowText("药品"));
        String[][] meds={{"bandage","绷带","400"},{"painkiller","止痛药","600"},{"surgery","手术包","1800"},{"medkit","医疗包","1200"}};
        for(final String[] m:meds){
            LinearLayout row=new LinearLayout(this);
            row.addView(rowText(m[1]+" ¥"+m[2]+" · 已存 "+save.meds.getOrDefault(m[0],0)));
            Button b=rowBtn("购买"); b.setOnClickListener(new View.OnClickListener(){ public void onClick(View v){ buyMed(m[0],1.0); showMarket(); } });
            row.addView(b); subBody.addView(row);
        }
        subBody.addView(rowText("出售战利品请到仓库。买车请到联络人·修车铺。"));
    }
    private void showModding(){
        openSub("改枪 / 配装");
        subBody.addView(rowText("配装预设（进世界时生效）"));
        String[][] presets={{"assault","突击：M4A1 + 2级甲"},{"sniper","狙击：莫辛 + 1级甲"},{"scav","搜刮：军刀 + 大背包"}};
        for(final String[] p:presets){
            LinearLayout row=new LinearLayout(this);
            row.addView(rowText(p[1]+(save.loadout.equals(p[0])?" · 使用中":"")));
            Button b=rowBtn(save.loadout.equals(p[0])?"使用中":"选择");
            b.setOnClickListener(new View.OnClickListener(){ public void onClick(View v){ save.loadout=p[0]; save.save(); showModding(); } });
            row.addView(b); subBody.addView(row);
        }
        subBody.addView(rowText("配件（买入自动安装，属性生效）"));
        String[][] at={{"reddot","红点瞄具 散布-30%","3000"},{"scope4","4倍镜","6000"},{"silencer","消音器 发现距离-40%","4500"},{"grip","垂直握把 后坐力-35%","2500"},{"stock","枪托 后坐力-20%","2500"},{"extmag","扩容弹匣 +50%","3500"}};
        for(final String[] a:at){
            boolean owned=Boolean.TRUE.equals(save.attachments.get(a[0]));
            LinearLayout row=new LinearLayout(this);
            row.addView(rowText(a[1]+" ¥"+a[2]));
            Button b=rowBtn(owned?"已安装":"购买安装"); b.setEnabled(!owned);
            b.setOnClickListener(new View.OnClickListener(){ public void onClick(View v){
                long price=Long.parseLong(a[2]); if(save.currency<price){ toast("科恩币不足"); return; }
                save.currency-=price; save.attachments.put(a[0],true); save.save(); showModding(); } });
            row.addView(b); subBody.addView(row);
        }
        subBody.addView(rowText("已拥有武器："+save.ownedWeapons.toString()));
    }
    private SeekBar sensSlider(float min,float max,float val,final TextView label,final String name,final java.util.function.Consumer<Float> apply){
        // min..max mapped to 0..280 steps of 0.01
        final SeekBar sb=new SeekBar(this); sb.setMax((int)((max-min)*100));
        sb.setProgress((int)((val-min)*100));
        label.setText(name+"："+String.format("%.2f",val));
        sb.setOnSeekBarChangeListener(new SeekBar.OnSeekBarChangeListener(){
            public void onProgressChanged(SeekBar s,int pr,boolean u){
                float v=min+pr/100f; label.setText(name+"："+String.format("%.2f",v));
                apply.accept(v); save.save(); pushSettingsToNative(); }
            public void onStartTrackingTouch(SeekBar s){} public void onStopTrackingTouch(SeekBar s){}
        });
        return sb;
    }
    // 0.9.8 "最高者权限" floating window: draggable bubble on the game screen;
    // tap opens the value editor. Plain in-game Views (no overlay permission).
    // Only the bubble/panel themselves consume touches; look-drag ignores them
    // via onControlRaw, so walk+look multi-touch is unaffected.
    private void buildAdminWindow(){
        adminBubble=mkBtn("最高者权限",13);
        adminBubble.setBackground(glass(90,140));
        FrameLayout.LayoutParams bp=new FrameLayout.LayoutParams(-2,-2);
        bp.gravity=Gravity.TOP|Gravity.LEFT; bp.leftMargin=(int)dp(16); bp.topMargin=(int)dp(330);
        adminBubble.setLayoutParams(bp);
        final float[] downXY=new float[2]; final int[] startM=new int[2]; final long[] downT=new long[1];
        adminBubble.setOnTouchListener(new View.OnTouchListener(){ public boolean onTouch(View v,MotionEvent e){
            FrameLayout.LayoutParams p=(FrameLayout.LayoutParams)v.getLayoutParams();
            if(e.getActionMasked()==MotionEvent.ACTION_DOWN){ downXY[0]=e.getRawX(); downXY[1]=e.getRawY(); startM[0]=p.leftMargin; startM[1]=p.topMargin; downT[0]=System.currentTimeMillis(); return true; }
            if(e.getActionMasked()==MotionEvent.ACTION_MOVE){ p.leftMargin=startM[0]+(int)(e.getRawX()-downXY[0]); p.topMargin=startM[1]+(int)(e.getRawY()-downXY[1]); v.setLayoutParams(p); return true; }
            if(e.getActionMasked()==MotionEvent.ACTION_UP){
                float moved=(float)Math.hypot(e.getRawX()-downXY[0],e.getRawY()-downXY[1]);
                if(moved<24&&System.currentTimeMillis()-downT[0]<400) toggleAdminPanel();
                return true; }
            return false; } });
        hud.addView(adminBubble);
        adminPanel=new LinearLayout(this); adminPanel.setOrientation(LinearLayout.VERTICAL);
        adminPanel.setBackground(glass(90,150)); adminPanel.setPadding(20,14,20,14);
        FrameLayout.LayoutParams pp=new FrameLayout.LayoutParams((int)dp(360),-2);
        pp.gravity=Gravity.TOP|Gravity.LEFT; pp.leftMargin=(int)dp(16); pp.topMargin=(int)dp(390);
        adminPanel.setLayoutParams(pp); adminPanel.setVisibility(View.GONE);
        hud.addView(adminPanel);
        updateAdminWindowVisibility();
    }
    private void updateAdminWindowVisibility(){
        if(adminBubble==null) return;
        boolean on=save!=null&&save.adminWindow;
        adminBubble.setVisibility(on?View.VISIBLE:View.GONE);
        if(!on&&adminPanel!=null) adminPanel.setVisibility(View.GONE);
    }
    private void toggleAdminPanel(){
        if(adminPanel.getVisibility()==View.VISIBLE){ adminPanel.setVisibility(View.GONE); return; }
        adminPanel.removeAllViews();
        adminPanel.addView(rowText("最高者权限（拖动即时生效并保存）"));
        TextView a1=rowText(""); adminPanel.addView(a1); adminPanel.addView(sensSlider(0.3f,3.0f,save.adminWalk,a1,"移动速度倍率",v->save.adminWalk=v));
        TextView a2=rowText(""); adminPanel.addView(a2); adminPanel.addView(sensSlider(0.3f,3.0f,save.adminSprint,a2,"疾跑速度倍率",v->save.adminSprint=v));
        TextView a3=rowText(""); adminPanel.addView(a3); adminPanel.addView(sensSlider(0.5f,2.0f,save.adminScale,a3,"人物大小",v->save.adminScale=v));
        TextView a4=rowText(""); adminPanel.addView(a4); adminPanel.addView(sensSlider(4.0f,40.0f,save.adminFlySpeed,a4,"升空速度",v->save.adminFlySpeed=v));
        TextView a5=rowText(""); adminPanel.addView(a5); adminPanel.addView(sensSlider(0.5f,3.0f,save.adminJump,a5,"跳跃高度倍率",v->save.adminJump=v));
        TextView a6=rowText(""); adminPanel.addView(a6); adminPanel.addView(sensSlider(0.1f,2.0f,save.adminGrav,a6,"重力倍率",v->save.adminGrav=v));
        adminPanel.addView(adminCb("升空/飞行（开：跳跃键上升，趴下下降）",save.adminFly,v->save.adminFly=v));
        adminPanel.addView(adminCb("无敌",save.adminGod,v->save.adminGod=v));
        adminPanel.addView(adminCb("无限弹药",save.adminInfAmmo,v->save.adminInfAmmo=v));
        LinearLayout row=new LinearLayout(this);
        Button rst=rowBtn("恢复默认"); rst.setOnClickListener(new View.OnClickListener(){ public void onClick(View v){
            save.adminWalk=1f; save.adminSprint=1f; save.adminScale=1f; save.adminFlySpeed=12f; save.adminJump=1f; save.adminGrav=1f;
            save.adminFly=false; save.adminGod=false; save.adminInfAmmo=false;
            save.save(); pushSettingsToNative(); toggleAdminPanel(); toggleAdminPanel(); toast("已恢复默认"); } });
        Button cls=rowBtn("关闭"); cls.setOnClickListener(new View.OnClickListener(){ public void onClick(View v){ adminPanel.setVisibility(View.GONE); } });
        row.addView(rst); row.addView(cls); adminPanel.addView(row);
        adminPanel.setVisibility(View.VISIBLE);
    }
    private CheckBox adminCb(String text,boolean val,final java.util.function.Consumer<Boolean> apply){
        CheckBox cb=new CheckBox(this); cb.setText(text); cb.setTextColor(Color.WHITE); cb.setChecked(val);
        cb.setOnCheckedChangeListener(new android.widget.CompoundButton.OnCheckedChangeListener(){
            public void onCheckedChanged(android.widget.CompoundButton b,boolean c){ apply.accept(c); save.save(); pushSettingsToNative(); } });
        return cb;
    }
    private void showSettings(){
        openSub("设置");
        // --- 灵敏度 (0.6 sliders, live-applied + persisted) ---
        subBody.addView(rowText("灵敏度（拖动即时生效并保存）"));
        TextView l1=rowText(""); subBody.addView(l1);
        subBody.addView(sensSlider(0.2f,3.0f,save.sens,l1,"视角灵敏度",v->save.sens=v));
        TextView l2=rowText(""); subBody.addView(l2);
        subBody.addView(sensSlider(0.2f,3.0f,save.sensAds,l2,"开镜灵敏度",v->save.sensAds=v));
        TextView l3=rowText(""); subBody.addView(l3);
        subBody.addView(sensSlider(0.2f,3.0f,save.gyroSens,l3,"陀螺仪灵敏度",v->save.gyroSens=v));
        TextView l4=rowText(""); subBody.addView(l4);
        subBody.addView(sensSlider(0.2f,3.0f,save.gyroSensAds,l4,"陀螺仪开镜灵敏度",v->save.gyroSensAds=v));
        TextView l5=rowText(""); subBody.addView(l5);
        subBody.addView(sensSlider(0.3f,2.5f,save.joySens,l5,"摇杆灵敏度",v->save.joySens=v));
        TextView l6=rowText(""); subBody.addView(l6);
        subBody.addView(sensSlider(0.0f,0.4f,save.joyDeadzone,l6,"摇杆死区",v->save.joyDeadzone=v));
        // --- 陀螺仪 ---
        subBody.addView(rowText("陀螺仪"+(hasGyro?"":"（设备无陀螺仪，已禁用）")));
        LinearLayout grow=new LinearLayout(this);
        String[][] gmodes={{"0","关闭"},{"1","始终开启"},{"2","开镜时开启"}};
        for(final String[] gm:gmodes){
            Button b=rowBtn(gm[1]+(save.gyroMode==Integer.parseInt(gm[0])?" ✓":""));
            b.setEnabled(hasGyro);
            b.setOnClickListener(new View.OnClickListener(){ public void onClick(View v){
                save.gyroMode=Integer.parseInt(gm[0]); save.save(); pushSettingsToNative(); showSettings(); } });
            grow.addView(b);
        }
        subBody.addView(grow);
        final CheckBox gyroSteerCb=new CheckBox(this); gyroSteerCb.setText("陀螺仪驾驶（倾斜手机转向）"); gyroSteerCb.setTextColor(Color.WHITE); gyroSteerCb.setChecked(save.gyroSteer); gyroSteerCb.setEnabled(hasGyro); subBody.addView(gyroSteerCb);
        final CheckBox gyroInvCb=new CheckBox(this); gyroInvCb.setText("陀螺仪方向反转（方向不对时开）"); gyroInvCb.setTextColor(Color.WHITE); gyroInvCb.setChecked(save.gyroInvert); gyroInvCb.setEnabled(hasGyro); subBody.addView(gyroInvCb);
        // 0.7: gyro calibration + reset position + debug info
        LinearLayout calibRow=new LinearLayout(this);
        Button calibBtn=rowBtn("陀螺仪校准"); calibBtn.setEnabled(hasGyro);
        calibBtn.setOnClickListener(new View.OnClickListener(){ public void onClick(View v){
            gyroBiasX=gyroX; gyroBiasY=gyroY; gyroBiasZ=gyroZ;
            try{ NativeBridge.nativeAction("gyroCalib"); }catch(Exception ignored){}
            toast("陀螺仪已校准（静止时漂移已归零）"); } });
        Button resetPosBtn=rowBtn("重置位置（脱困）");
        resetPosBtn.setOnClickListener(new View.OnClickListener(){ public void onClick(View v){
            try{ NativeBridge.nativeAction("resetPos"); }catch(Exception ignored){}
            toast("已回到出生点（主路）"); } });
        calibRow.addView(calibBtn); calibRow.addView(resetPosBtn); subBody.addView(calibRow);
        String dbg="调试：暂无游戏数据（进入世界后显示）";
        if(lastState!=null) dbg=String.format("调试：位置 (%.1f, %.1f) · 朝向 %.2f · %.0f FPS · 生命 %d",
            lastState.optDouble("px",0), lastState.optDouble("pz",0), lastState.optDouble("yaw",0),
            lastState.optDouble("fps",0), lastState.optInt("hp",0));
        subBody.addView(rowText(dbg));
        subBody.addView(rowText("音量"));
        final SeekBar vol=new SeekBar(this); vol.setMax(10); vol.setProgress((int)(save.vol*10));
        vol.setOnSeekBarChangeListener(new SeekBar.OnSeekBarChangeListener(){
            public void onProgressChanged(SeekBar s,int pr,boolean u){ save.vol=pr/10f; save.save(); }
            public void onStartTrackingTouch(SeekBar s){} public void onStopTrackingTouch(SeekBar s){} });
        subBody.addView(vol);
        subBody.addView(rowText("画质（麒麟985 建议均衡；高清=4xMSAA+阴影+全纹理）"));
        LinearLayout qrow=new LinearLayout(this);
        for(final String[] q:new String[][]{{"smooth","流畅"},{"balanced","均衡"},{"hd","高清"}}){
            Button b=rowBtn(q[1]+(save.quality.equals(q[0])?" ✓":""));
            b.setOnClickListener(new View.OnClickListener(){ public void onClick(View v){ save.quality=q[0]; save.save(); pushSettingsToNative(); showSettings(); } });
            qrow.addView(b);
        }
        subBody.addView(qrow);
        final CheckBox fpsCb=new CheckBox(this); fpsCb.setText("显示 FPS"); fpsCb.setTextColor(Color.WHITE); fpsCb.setChecked(save.showFps); subBody.addView(fpsCb);
        final CheckBox invYCb=new CheckBox(this); invYCb.setText("反转视角Y轴"); invYCb.setTextColor(Color.WHITE); invYCb.setChecked(save.invertY); subBody.addView(invYCb);
        final CheckBox invMCb=new CheckBox(this); invMCb.setText("移动方向反转（默认关，已修复前进/横移）"); invMCb.setTextColor(Color.WHITE); invMCb.setChecked(save.invertMove); subBody.addView(invMCb);
        final CheckBox fpCb=new CheckBox(this); fpCb.setText("第一人称（关=第三人称骨骼角色）"); fpCb.setTextColor(Color.WHITE); fpCb.setChecked(save.firstPerson); subBody.addView(fpCb);
        final CheckBox glassCb=new CheckBox(this); glassCb.setText("液态玻璃真模糊+折射（关=假玻璃省电）"); glassCb.setTextColor(Color.WHITE); glassCb.setChecked(save.glassBlur); subBody.addView(glassCb);
        final CheckBox npcCb=new CheckBox(this); npcCb.setText("对掏靶子人/行人（默认开，关了就没有靶子打）"); npcCb.setTextColor(Color.WHITE); npcCb.setChecked(save.npcsEnabled); subBody.addView(npcCb); // 0.9.8 arena targets default ON
        // 0.9.9 world + game mode selectors (persisted, applied live)
        subBody.addView(rowText("地图（切换后立即生效，方块修改会重置）："));
        LinearLayout wrow=new LinearLayout(this);
        for(final String[] w:new String[][]{{"1","平地测试"},{"0","中央对掏场"}}){
            Button b=rowBtn(w[1]+(save.worldMode==Integer.parseInt(w[0])?" ✓":""));
            b.setOnClickListener(new View.OnClickListener(){ public void onClick(View v){
                save.worldMode=Integer.parseInt(w[0]); save.save(); pushSettingsToNative(); showSettings(); } });
            wrow.addView(b);
        }
        subBody.addView(wrow);
        subBody.addView(rowText("游戏模式：创造（无血条/无限方块/可飞行）· 生存（有血条/方块有限/会饿会死）"));
        LinearLayout grow2=new LinearLayout(this);
        for(final String[] g:new String[][]{{"1","创造模式"},{"0","生存模式"}}){
            Button b=rowBtn(g[1]+(save.gameMode==Integer.parseInt(g[0])?" ✓":""));
            b.setOnClickListener(new View.OnClickListener(){ public void onClick(View v){
                save.gameMode=Integer.parseInt(g[0]);
                if(save.gameMode==1){ // creative: all weapons available in warehouse
                    for(String wid:new String[]{"akm","m4a1","mp5","s12k","mosin","pistol","knife"})
                        if(!save.ownedWeapons.contains(wid)) save.ownedWeapons.add(wid);
                }
                save.save(); pushSettingsToNative(); showSettings(); } });
            grow2.addView(b);
        }
        subBody.addView(grow2);
        final CheckBox gltfCb=new CheckBox(this); gltfCb.setText("glTF 模型（展示步枪 + 枪械外观）"); gltfCb.setTextColor(Color.WHITE); gltfCb.setChecked(save.gltfTest); subBody.addView(gltfCb);
        gltfCb.setOnCheckedChangeListener((b,c)->{ save.gltfTest=c; save.save(); pushSettingsToNative(); });
        Button lanBtn=rowBtn("局域网联机（创建/加入房间）");
        lanBtn.setOnClickListener(new View.OnClickListener(){ public void onClick(View v){ showLan(); } });
        subBody.addView(lanBtn);
        final CheckBox touchCb=new CheckBox(this); touchCb.setText("触控调试（显示指针ID/区域，截图反馈用）"); touchCb.setTextColor(Color.WHITE); touchCb.setChecked(save.touchDebug); subBody.addView(touchCb); // 0.9.4
        // 0.9.6 CGTE engine demo section (dormant modules, default off)
        subBody.addView(rowText("CGTE Engine 0.9.8 · 引擎演示（通用模块，默认关）"));
        final CheckBox terCb=new CheckBox(this); terCb.setText("程序地形测试（种子地形岛，区块流式加载）"); terCb.setTextColor(Color.WHITE); terCb.setChecked(save.demoTerrain); subBody.addView(terCb);
        final CheckBox voxCb=new CheckBox(this); voxCb.setText("方块测试（开火键挖方块，互动键放方块）"); voxCb.setTextColor(Color.WHITE); voxCb.setChecked(save.demoVoxel); subBody.addView(voxCb);
        final CheckBox dbgCb=new CheckBox(this); dbgCb.setText("区块调试显示（金=永久/绿=活跃/黄=半刷新/灰=卸载）"); dbgCb.setTextColor(Color.WHITE); dbgCb.setChecked(save.chunkDebug); subBody.addView(dbgCb);
        subBody.addView(rowText("更新服务器地址（version.json）"));
        final EditText urlEt=new EditText(this); urlEt.setText(save.updateUrl); urlEt.setTextColor(Color.WHITE); subBody.addView(urlEt);
        // 0.9.8 settings-persistence fix: immediate save+push on every toggle
        android.widget.CompoundButton.OnCheckedChangeListener imm=(b,c)->{ save.save(); pushSettingsToNative(); };
        gyroSteerCb.setOnCheckedChangeListener((b,c)->{ save.gyroSteer=c; imm.onCheckedChanged(b,c); });
        gyroInvCb.setOnCheckedChangeListener((b,c)->{ save.gyroInvert=c; imm.onCheckedChanged(b,c); });
        fpsCb.setOnCheckedChangeListener((b,c)->{ save.showFps=c; imm.onCheckedChanged(b,c); });
        invYCb.setOnCheckedChangeListener((b,c)->{ save.invertY=c; imm.onCheckedChanged(b,c); });
        invMCb.setOnCheckedChangeListener((b,c)->{ save.invertMove=c; imm.onCheckedChanged(b,c); });
        fpCb.setOnCheckedChangeListener((b,c)->{ save.firstPerson=c; imm.onCheckedChanged(b,c); });
        glassCb.setOnCheckedChangeListener((b,c)->{ save.glassBlur=c; imm.onCheckedChanged(b,c); });
        npcCb.setOnCheckedChangeListener((b,c)->{ save.npcsEnabled=c; imm.onCheckedChanged(b,c); });
        touchCb.setOnCheckedChangeListener((b,c)->{ save.touchDebug=c; if(hudTouch!=null) hudTouch.setVisibility(c?View.VISIBLE:View.GONE); imm.onCheckedChanged(b,c); });
        terCb.setOnCheckedChangeListener((b,c)->{ save.demoTerrain=c; imm.onCheckedChanged(b,c); });
        voxCb.setOnCheckedChangeListener((b,c)->{ save.demoVoxel=c; imm.onCheckedChanged(b,c); });
        dbgCb.setOnCheckedChangeListener((b,c)->{ save.chunkDebug=c; imm.onCheckedChanged(b,c); });
        urlEt.setOnFocusChangeListener((v,has)->{ if(!has){ String u=urlEt.getText().toString().trim(); if(u.length()>0){ save.updateUrl=u; save.save(); } } });
        // 0.9.8 最高者权限 entry: toggles the in-game floating window (persisted)
        Button adminBtn=rowBtn("最高者权限（浮动窗口）："+(save.adminWindow?"开 ✓":"关"));
        adminBtn.setOnClickListener(new View.OnClickListener(){ public void onClick(View v){
            save.adminWindow=!save.adminWindow; save.save(); updateAdminWindowVisibility();
            toast(save.adminWindow?"浮动窗口已开：进游戏点「最高者权限」改数值":"浮动窗口已关"); showSettings(); } });
        subBody.addView(adminBtn);
        Button saveBtn=rowBtn("保存设置");
        saveBtn.setOnClickListener(new View.OnClickListener(){ public void onClick(View v){
            save.showFps=fpsCb.isChecked(); save.invertY=invYCb.isChecked(); save.invertMove=invMCb.isChecked();
            save.firstPerson=fpCb.isChecked(); save.glassBlur=glassCb.isChecked();
            save.gyroSteer=gyroSteerCb.isChecked(); save.gyroInvert=gyroInvCb.isChecked();
            save.npcsEnabled=npcCb.isChecked(); // 0.9.1
            save.touchDebug=touchCb.isChecked(); if(hudTouch!=null) hudTouch.setVisibility(save.touchDebug?View.VISIBLE:View.GONE); // 0.9.4
            save.demoTerrain=terCb.isChecked(); save.demoVoxel=voxCb.isChecked(); save.chunkDebug=dbgCb.isChecked(); // 0.9.6 CGTE demos
            String u=urlEt.getText().toString().trim(); if(u.length()>0) save.updateUrl=u;
            save.save(); pushSettingsToNative(); toast("设置已保存"); } });
        subBody.addView(saveBtn);
        Button editBtn=rowBtn("🎛 编辑按键布局");
        editBtn.setOnClickListener(new View.OnClickListener(){ public void onClick(View v){ openLayoutEditor(); } });
        subBody.addView(editBtn);
        Button resetBtn=rowBtn("恢复默认布局");
        resetBtn.setOnClickListener(new View.OnClickListener(){ public void onClick(View v){ layoutObj=defaultLayout(); save.buttonLayoutJson=layoutObj.toString(); save.save(); applyLayout(); toast("布局已恢复默认"); } });
        subBody.addView(resetBtn);
        Button updBtn=rowBtn("检查更新");
        updBtn.setOnClickListener(new View.OnClickListener(){ public void onClick(View v){ checkUpdate(true); } });
        subBody.addView(updBtn);
        subBody.addView(rowText("存档备份 / 导入旧存档\n可导入旧版导出的存档文本，仓库/武器/设置都会迁移（金钱系统已取消，旧字段自动忽略）。"));
        final EditText saveEt=new EditText(this); saveEt.setHint("粘贴旧版导出的存档文本"); saveEt.setTextColor(Color.WHITE); saveEt.setMinLines(4);
        subBody.addView(saveEt);
        LinearLayout srow=new LinearLayout(this);
        Button exp=rowBtn("导出存档"); exp.setOnClickListener(new View.OnClickListener(){ public void onClick(View v){ saveEt.setText(save.exportText()); toast("已导出，复制保存好"); } });
        Button imp=rowBtn("导入存档"); imp.setOnClickListener(new View.OnClickListener(){ public void onClick(View v){
            boolean ok=save.importText(saveEt.getText().toString());
            if(ok){ layoutObj=null; applyLayout(); pushSaveToNative(); toast("导入成功，账号数据已迁移"); showSettings(); } else toast("导入失败：格式不对"); } });
        srow.addView(exp); srow.addView(imp); subBody.addView(srow);
        subBody.addView(rowText("CGTE Engine v"+VERSION+"（原 NOVA ENGINE）· 适配华为 Nova 7 Pro (JER-AN20) · 陀螺仪："+(hasGyro?"可用":"无")+" · License: MIT"));
    }

    // ---------- sounds (generated wav + SoundPool) ----------
    private void initSounds(){
        try{
            soundPool=new android.media.SoundPool.Builder().setMaxStreams(10).build();
            sndShot=soundPool.load(writeWav("shot.wav",genNoise(0.13,0.9,1800)),1);
            sndHorn=soundPool.load(writeWav("horn.wav",genTone(0.35,420,0.6)),1);
            sndCrash=soundPool.load(writeWav("crash.wav",genNoise(0.35,0.55,1100)),1); // 0.9.5 less boomy
            sndSwing=soundPool.load(writeWav("swing.wav",genNoise(0.09,0.35,900)),1);
            sndBusted=soundPool.load(writeWav("busted.wav",genTone(0.4,660,0.5)),1);
            // 0.9.3: ambient + driving loops and one-shots (all procedural, RMS-checked host-side)
            sndEngine=soundPool.load(writeWav("engine.wav",genEngine()),1);
            sndRoad=soundPool.load(writeWav("road.wav",genLoopNoise(1.5,0.5,500)),1);
            sndWind=soundPool.load(writeWav("wind.wav",genLoopNoise(2.0,0.55,900)),1);
            sndCity=soundPool.load(writeWav("city.wav",genLoopNoise(3.0,0.35,250)),1);
            sndSea=soundPool.load(writeWav("sea.wav",genSea()),1);
            sndJoint=soundPool.load(writeWav("joint.wav",genThump()),1);
            sndGull=soundPool.load(writeWav("gull.wav",genGull()),1);
            sndStep=soundPool.load(writeWav("step.wav",genNoise(0.07,0.5,700)),1);
            sndDoor=soundPool.load(writeWav("door.wav",genThump()),1);
            sndLand=soundPool.load(writeWav("land.wav",genThump()),1);   // 0.9.4 landing thump
            sndSplash=soundPool.load(writeWav("splash.wav",genNoise(0.18,0.55,500)),1); // 0.9.4 shore splash
            sndRain=soundPool.load(writeWav("rain.wav",genLoopNoise(2.5,0.5,1600)),1);   // 0.9.5 rain patter loop
            sndThunder=soundPool.load(writeWav("thunder.wav",genNoise(1.4,0.8,140)),1);  // 0.9.5 distant thunder rumble
        }catch(Exception ignored){}
    }
    /** Looped filtered noise (seamless-ish: crossfaded ends). */
    private byte[] genLoopNoise(double sec,double vol,double decayHz){
        int rate=22050, n=(int)(rate*sec); byte[] d=new byte[n*2]; double lp=0; double a=Math.min(1,decayHz/rate*6.28);
        java.util.Random r=new java.util.Random(7); double[] s=new double[n];
        for(int i=0;i<n;i++){ double w=r.nextDouble()*2-1; lp+=a*(w-lp); s[i]=lp; }
        int fade=rate/10;
        for(int i=0;i<fade;i++){ double f=(double)i/fade; s[i]=s[i]*f+s[n-fade+i]*(1-f); }
        for(int i=0;i<n;i++){ short v=(short)(s[i]*vol*30000); d[i*2]=(byte)(v&0xff); d[i*2+1]=(byte)((v>>8)&0xff); }
        return d;
    }
    /** Engine hum: 55Hz fundamental + harmonics, 1s seamless loop (integer cycles). */
    private byte[] genEngine(){
        int rate=22050, n=rate; byte[] d=new byte[n*2];
        for(int i=0;i<n;i++){ double t=(double)i/rate;
            double v=Math.sin(2*Math.PI*55*t)*0.6+Math.sin(2*Math.PI*110*t)*0.3+Math.sin(2*Math.PI*165*t)*0.15;
            short s=(short)(v*0.55*30000); d[i*2]=(byte)(s&0xff); d[i*2+1]=(byte)((s>>8)&0xff); }
        return d;
    }
    /** Sea waves: filtered noise with slow 4s swell envelope, seamless loop. */
    private byte[] genSea(){
        int rate=22050, n=rate*4; byte[] d=new byte[n*2]; double lp=0; double a=Math.min(1,600.0/rate*6.28);
        java.util.Random r=new java.util.Random(11); double[] s=new double[n];
        for(int i=0;i<n;i++){ double w=r.nextDouble()*2-1; lp+=a*(w-lp); s[i]=lp; }
        int fade=rate/5;
        for(int i=0;i<fade;i++){ double f=(double)i/fade; s[i]=s[i]*f+s[n-fade+i]*(1-f); }
        for(int i=0;i<n;i++){ double env=0.45+0.55*Math.pow(0.5+0.5*Math.sin(2*Math.PI*i/(double)n),1.5);
            short v=(short)(s[i]*env*0.7*30000); d[i*2]=(byte)(v&0xff); d[i*2+1]=(byte)((v>>8)&0xff); }
        return d;
    }
    /** Short low thump (bridge expansion joint / car door). */
    private byte[] genThump(){
        int rate=22050, n=(int)(rate*0.16); byte[] d=new byte[n*2];
        for(int i=0;i<n;i++){ double t=(double)i/rate; double env=Math.exp(-t*28);
            double v=Math.sin(2*Math.PI*70*t)*env;
            short s=(short)(v*0.9*30000); d[i*2]=(byte)(s&0xff); d[i*2+1]=(byte)((s>>8)&0xff); }
        return d;
    }
    /** Seagull cry: two descending chirps. */
    private byte[] genGull(){
        int rate=22050, n=(int)(rate*0.7); byte[] d=new byte[n*2];
        for(int i=0;i<n;i++){ double t=(double)i/rate; double v=0;
            double t1=t, t2=t-0.32;
            if(t1>=0&&t1<0.28) v+=Math.sin(2*Math.PI*(1400-900*t1/0.28)*t1)*Math.sin(Math.PI*t1/0.28)*0.5;
            if(t2>=0&&t2<0.28) v+=Math.sin(2*Math.PI*(1300-800*t2/0.28)*t2)*Math.sin(Math.PI*t2/0.28)*0.45;
            short s=(short)(v*30000); d[i*2]=(byte)(s&0xff); d[i*2+1]=(byte)((s>>8)&0xff); }
        return d;
    }
    private int startLoop(int snd,float vol){
        if(soundPool==null||snd==0) return 0;
        return soundPool.play(snd,vol,vol,1,-1,1.0f);
    }
    private void setLoopVol(int stream,float vol,float rate){
        if(soundPool==null||stream==0) return;
        soundPool.setVolume(stream,vol,vol);
        if(rate>0) soundPool.setRate(stream,rate);
    }
    private void stopLoop(int stream){ if(soundPool!=null&&stream!=0) soundPool.stop(stream); }
    /** 0.9.3: per-tick ambient/driving audio from native state (hudLoop). */
    private void updateAudio(JSONObject s){
        if(soundPool==null) return;
        float vol=save.vol;
        boolean driving=s.optInt("driving")==1;
        double spdKmh=s.optDouble("speed",0);
        double pz=s.optDouble("pz",0);
        boolean onBridge=s.optInt("onBridge")==1;
        // city ambience always in game (quiet), sea near harbour
        if(strCity==0) strCity=startLoop(sndCity,vol*0.35f); else setLoopVol(strCity,vol*0.35f,1.0f);
        // 0.9.5 rain patter loop + occasional delayed thunder while raining
        boolean raining=s.optInt("rain")==1;
        lastCrashVol=(float)s.optDouble("crashVol",0.6);
        float rainV=raining?vol*0.55f:0f;
        if(strRain==0&&rainV>0) strRain=startLoop(sndRain,rainV); else setLoopVol(strRain,rainV,1.0f);
        if(raining&&sndThunder!=0){
            long nowMs=System.currentTimeMillis();
            if(nextThunderMs==0) nextThunderMs=nowMs+4000+(long)(Math.random()*8000);
            if(nowMs>=nextThunderMs){ soundPool.play(sndThunder,vol*0.8f,vol*0.8f,1,0,1.0f); nextThunderMs=nowMs+9000+(long)(Math.random()*14000); }
        } else nextThunderMs=0;
        float seaV=(float)(Math.abs(pz)<700?vol*0.5f:0f);
        if(strSea==0&&seaV>0) strSea=startLoop(sndSea,seaV); else setLoopVol(strSea,seaV,1.0f);
        if(driving){
            float engV=vol*(0.20f+0.28f*(float)Math.min(1.0,spdKmh/120.0)); // 0.9.5 quieter engine
            float rate=0.8f+(float)Math.min(1.2,spdKmh/90.0); // pitch rises with speed
            if(strEngine==0) strEngine=startLoop(sndEngine,engV); else setLoopVol(strEngine,engV,rate);
            float roadV=vol*(float)Math.min(0.8,spdKmh/150.0);
            if(strRoad==0) strRoad=startLoop(sndRoad,roadV); else setLoopVol(strRoad,roadV,1.0f);
            float windV=onBridge?vol*(float)Math.min(0.9,0.3+spdKmh/120.0):0f;
            if(strWind==0&&windV>0) strWind=startLoop(sndWind,windV); else setLoopVol(strWind,windV,1.0f);
            // expansion-joint thumps every 24m on the bridge
            if(onBridge&&spdKmh>8){
                double jz=Math.floor(pz/24.0);
                if(jz!=Math.floor(lastJointZ/24.0)&&lastJointZ!=0&&sndJoint!=0) soundPool.play(sndJoint,vol,vol,1,0,1.0f);
            }
            lastJointZ=(float)pz;
        } else {
            stopLoop(strEngine); strEngine=0; stopLoop(strRoad); strRoad=0; stopLoop(strWind); strWind=0;
            // footsteps while walking (joystick pushed, on foot)
            double jm=Math.hypot(joystick.dx,joystick.dy);
            if(jm>0.25){
                long now=System.currentTimeMillis();
                long interval=jm>0.9?300:420;
                if(now-lastStepMs>interval&&sndStep!=0){ soundPool.play(sndStep,vol*0.7f,vol*0.7f,1,0,1.0f); lastStepMs=now; }
            }
        }
    }
    private byte[] genNoise(double sec,double vol,double decayHz){
        int rate=22050, n=(int)(rate*sec); byte[] d=new byte[n*2]; double lp=0; double a=Math.min(1,decayHz/rate*6.28);
        java.util.Random r=new java.util.Random(42);
        for(int i=0;i<n;i++){ double w=r.nextDouble()*2-1; lp+=a*(w-lp); double env=1.0-(double)i/n;
            short v=(short)(lp*vol*env*30000); d[i*2]=(byte)(v&0xff); d[i*2+1]=(byte)((v>>8)&0xff); }
        return d;
    }
    private byte[] genTone(double sec,double freq,double vol){
        int rate=22050, n=(int)(rate*sec); byte[] d=new byte[n*2];
        for(int i=0;i<n;i++){ double v=Math.sin(2*Math.PI*freq*i/rate)*vol*(1.0-(double)i/n*0.4);
            short s=(short)(v*30000); d[i*2]=(byte)(s&0xff); d[i*2+1]=(byte)((s>>8)&0xff); }
        return d;
    }
    private String writeWav(String name,byte[] pcm)throws Exception{
        java.io.File f=new java.io.File(getCacheDir(),name);
        java.io.FileOutputStream o=new java.io.FileOutputStream(f);
        int rate=22050; byte[] h=new byte[44];
        System.arraycopy("RIFF".getBytes("ASCII"),0,h,0,4); put32(h,4,36+pcm.length);
        System.arraycopy("WAVEfmt ".getBytes("ASCII"),0,h,8,8); put32(h,16,16); put16(h,20,1); put16(h,22,1);
        put32(h,24,rate); put32(h,28,rate*2); put16(h,32,2); put16(h,34,16);
        System.arraycopy("data".getBytes("ASCII"),0,h,36,4); put32(h,40,pcm.length);
        o.write(h); o.write(pcm); o.close(); return f.getAbsolutePath();
    }
    private void put32(byte[] b,int o,int v){ b[o]=(byte)v; b[o+1]=(byte)(v>>8); b[o+2]=(byte)(v>>16); b[o+3]=(byte)(v>>24); }
    private void put16(byte[] b,int o,int v){ b[o]=(byte)v; b[o+1]=(byte)(v>>8); }
    private void playSound(String s){
        if(soundPool==null) return;
        int id=s.equals("shot")?sndShot:s.equals("horn")?sndHorn:s.equals("crash")?sndCrash:s.equals("swing")?sndSwing:s.equals("busted")?sndBusted:s.equals("gull")?sndGull:s.equals("door")?sndDoor:s.equals("land")?sndLand:s.equals("splash")?sndSplash:0;
        float pv=save.vol;
        if(s.equals("crash")) pv=save.vol*Math.max(0.15f,Math.min(1.0f,lastCrashVol)); // 0.9.5 impact-scaled
        if(id!=0) soundPool.play(id,pv,pv,1,0,1.0f);
    }

    // ---------- shops / garage / phone (GTA) ----------
    private void showShop(String type){
        if(!inGame) return;
        paused=true;
        final String t=type;
        openSub(t.equals("gun")?"枪店":t.equals("pharm")?"药店":t.equals("store")?"便利店":t.equals("clothes")?"服装店":t.equals("car")?"车行":t.equals("clinic")?"诊所":t.equals("safe")?"安全屋":"车库 · 改车");
        subBody.addView(rowText("科恩币 ¥"+save.currency));
        if(t.equals("gun")){
            for(final String[] w:WEAPONS){
                LinearLayout row=new LinearLayout(this);
                row.addView(rowIcon(Icons.weapon(w[0],56),56));
                row.addView(rowText(w[1]+" ¥"+w[2]));
                Button b=rowBtn(save.ownedWeapons.contains(w[0])?"已拥有":"购买");
                b.setOnClickListener(new View.OnClickListener(){ public void onClick(View v){ buyWeapon(w[0],1.0); showShop(t); } });
                row.addView(b); subBody.addView(row);
            }
            subBody.addView(rowText("配件请到主页「改枪 / 配装」。"));
        } else if(t.equals("pharm")||t.equals("store")){
            String[][] meds={{"bandage","绷带","400"},{"painkiller","止痛药","600"},{"surgery","手术包","1800"},{"medkit","医疗包","1200"}};
            for(final String[] m:meds){
                LinearLayout row=new LinearLayout(this);
                row.addView(rowIcon(Icons.item(m[1],1,56),56));
                row.addView(rowText(m[1]+" ¥"+m[2]+" · 已存 "+save.meds.getOrDefault(m[0],0)));
                Button b=rowBtn("购买"); b.setOnClickListener(new View.OnClickListener(){ public void onClick(View v){ buyMed(m[0],1.0); showShop(t); } });
                row.addView(b); subBody.addView(row);
            }
        } else if(t.equals("clothes")){
            String[] names={"天蓝","红色","绿色","黄色","紫色","黑色"};
            for(int i=0;i<names.length;i++){
                final int idx=i;
                LinearLayout row=new LinearLayout(this);
                row.addView(rowText("服装："+names[i]+" ¥800"+(save.outfitColor==idx?" · 穿着中":"")));
                Button b=rowBtn(save.outfitColor==idx?"穿着中":"购买穿上");
                b.setOnClickListener(new View.OnClickListener(){ public void onClick(View v){
                    if(save.currency<800){ toast("科恩币不足"); return; }
                    save.currency-=800; save.outfitColor=idx; save.save(); pushSaveToNative(); showShop(t); } });
                row.addView(b); subBody.addView(row);
            }
        } else if(t.equals("car")){
            String[][] cars={{"sedan","轿车","15000"},{"pickup","皮卡","18000"},{"suv","SUV","22000"},{"taxi","出租车","16000"},{"moto","摩托车","8000"}};
            for(final String[] c:cars){
                LinearLayout row=new LinearLayout(this);
                row.addView(rowIcon(Icons.menu("car",56),56));
                row.addView(rowText(c[1]+" ¥"+c[2]+(save.ownedVehicles.contains(c[0])?" · 已拥有（车库取车）":"")));
                Button b=rowBtn(save.ownedVehicles.contains(c[0])?"已拥有":"购买");
                b.setOnClickListener(new View.OnClickListener(){ public void onClick(View v){
                    long price=Long.parseLong(c[2]); if(save.currency<price){ toast("科恩币不足"); return; }
                    save.currency-=price; if(!save.ownedVehicles.contains(c[0])) save.ownedVehicles.add(c[0]);
                    save.save(); pushSaveToNative(); toast("已买入"+c[1]+"，车库门口取车"); showShop(t); } });
                row.addView(b); subBody.addView(row);
            }
        } else if(t.equals("clinic")){
            Button b=rowBtn("治疗 ¥300（回满生命）");
            b.setOnClickListener(new View.OnClickListener(){ public void onClick(View v){
                if(save.currency<300){ toast("科恩币不足"); return; }
                save.currency-=300; save.save(); NativeBridge.nativeAction("heal"); toast("已治疗"); showShop(t); } });
            subBody.addView(b);
        } else if(t.equals("safe")){
            Button b=rowBtn("休息并保存");
            b.setOnClickListener(new View.OnClickListener(){ public void onClick(View v){
                pullNativeToSave(); save.save(); NativeBridge.nativeAction("heal"); toast("已保存，状态恢复"); } });
            subBody.addView(b);
            subBody.addView(rowText("安全屋：保存进度、恢复状态。仓库物品不会丢失。"));
        } else if(t.equals("garage")){
            double hp=lastState!=null?lastState.optDouble("carHp",100):100;
            subBody.addView(rowText("当前车辆车况 "+Math.round(hp)+"% · 已拥有车辆 "+save.ownedVehicles.size()+" 辆"));
            Button rep=rowBtn("维修 ¥"+Math.max(0,Math.round((100-hp)*20)));
            rep.setOnClickListener(new View.OnClickListener(){ public void onClick(View v){
                double h2=lastState!=null?lastState.optDouble("carHp",100):100;
                long cost=Math.max(0,Math.round((100-h2)*20));
                if(save.currency<cost){ toast("科恩币不足"); return; }
                save.currency-=cost; save.save(); NativeBridge.nativeAction("repair"); toast("已维修"); showShop(t); } });
            subBody.addView(rep);
            String[] cols={"红色","蓝色","黑色","白色","黄色","绿色"};
            for(int i=0;i<cols.length;i++){
                final int idx=i;
                LinearLayout row=new LinearLayout(this);
                row.addView(rowText("喷漆："+cols[i]+" ¥1000"+(save.carColor==idx?" · 当前":"")));
                Button b=rowBtn("喷漆"); b.setOnClickListener(new View.OnClickListener(){ public void onClick(View v){
                    if(save.currency<1000){ toast("科恩币不足"); return; }
                    save.currency-=1000; save.carColor=idx; save.save(); pushSaveToNative(); showShop(t); } });
                row.addView(b); subBody.addView(row);
            }
            Button up=rowBtn("升级引擎 Lv"+save.carUpgrade+"（¥5000/级，极速+）");
            up.setOnClickListener(new View.OnClickListener(){ public void onClick(View v){
                if(save.currency<5000){ toast("科恩币不足"); return; }
                save.currency-=5000; save.carUpgrade++; save.save(); pushSaveToNative(); toast("引擎已升级 Lv"+save.carUpgrade); showShop(t); } });
            subBody.addView(up);
        }
        Button close=rowBtn("离开商店（继续游戏）");
        close.setOnClickListener(new View.OnClickListener(){ public void onClick(View v){
            subScreen.setVisibility(View.GONE); paused=false; } });
        subBody.addView(close);
    }
    // ---------- 0.9.3 phone: raise 3D phone -> NOVA OS apps UI ----------
    private boolean phoneRaised=false;
    private long phoneDownT=0;
    private void onPhoneBtn(){ toast("手机已取消（0.9.9 改为我的世界方向）"); if(true) return;
        if(!inGame) return;
        if(!phoneRaised){
            phoneRaised=true;
            NativeBridge.nativeSetPhoneOut(true);
            toast("已掏出手机，再按一次打开 NOVA OS（长按收起）");
        } else {
            showNovaPhone();
        }
    }
    private void lowerPhone(){ if(true) return; // 0.9.9 phone removed
        phoneRaised=false;
        try{ NativeBridge.nativeSetPhoneOut(false); }catch(Throwable ignored){}
    }
    /** NOVA OS home screen recreated in Java (style after the user's NOVA OS
     *  phone project: status bar, NOVA brand, big clock, weather widget,
     *  search bar, 4-column gradient app grid + dock, liquid glass). */
    private void showNovaPhone(){
        if(!inGame) return;
        paused=true;
        openSub("NOVA OS");
        // status bar: game clock + battery
        LinearLayout status=new LinearLayout(this); status.setOrientation(LinearLayout.HORIZONTAL);
        String clock="--:--";
        if(lastState!=null){ double dt2=lastState.optDouble("dayTime",10); int hh=(int)dt2, mm=(int)((dt2-hh)*60); clock=String.format("%02d:%02d",hh,mm); }
        int batt=100;
        try{ android.content.Intent bi=registerReceiver(null,new android.content.IntentFilter(android.content.Intent.ACTION_BATTERY_CHANGED));
            if(bi!=null) batt=bi.getIntExtra(android.os.BatteryManager.EXTRA_LEVEL,100); }catch(Exception ignored){}
        TextView st1=rowText(clock+"  ·  NOVA OS"); TextView st2=rowText("🔋 "+batt+"%");
        status.addView(st1); status.addView(st2); subBody.addView(status);
        TextView brand=mkText("N O V A",30,Color.WHITE); brand.setTypeface(android.graphics.Typeface.DEFAULT_BOLD);
        subBody.addView(brand);
        TextView bigClock=mkText(clock,44,Color.WHITE); bigClock.setTypeface(android.graphics.Typeface.DEFAULT_BOLD);
        subBody.addView(bigClock);
        String weather=lastState!=null&&lastState.optInt("rain")==1?"🌧 下雨，出行注意":"🌤️ 美好的一天，从这里开始";
        LinearLayout wgt=new LinearLayout(this); wgt.setOrientation(LinearLayout.VERTICAL); wgt.setBackground(glass(70,120)); wgt.setPadding(18,12,18,12);
        wgt.addView(rowText(weather)); wgt.addView(rowText("欢迎回来 · 你的数字空间已准备就绪"));
        subBody.addView(wgt);
        final android.widget.EditText search=new android.widget.EditText(this);
        search.setHint("⌕ 搜索应用与功能"); search.setTextColor(Color.WHITE); search.setHintTextColor(Color.argb(150,255,255,255));
        search.setBackground(glass(55,100)); search.setPadding(18,10,18,10);
        subBody.addView(search);
        final GridLayout grid=new GridLayout(this); grid.setColumnCount(4);
        subBody.addView(grid);
        final String[][] apps={
            {"电话","☎","#34c759"},{"任务","✓","#ff9500"},{"地图","◎","#0a84ff"},{"浏览器","🌐","#5e5ce6"},
            {"计算器","🧮","#ff6482"},{"设置","⚙","#8e8e93"},{"相机","📷","#ffd60a"},{"仓库","🎒","#64d2ff"}};
        final Runnable[] rebuild=new Runnable[1];
        rebuild[0]=new Runnable(){ public void run(){
            grid.removeAllViews();
            String q=search.getText().toString().trim();
            for(final String[] a:apps){
                if(q.length()>0&&!a[0].contains(q)) continue;
                LinearLayout cell=new LinearLayout(MainActivity.this); cell.setOrientation(LinearLayout.VERTICAL); cell.setGravity(Gravity.CENTER);
                TextView icon=mkText(a[1],26,Color.WHITE); icon.setGravity(Gravity.CENTER);
                GradientDrawable gd=new GradientDrawable(GradientDrawable.Orientation.TL_BR,
                    new int[]{Color.parseColor(a[2]),Color.argb(255,30,30,60)});
                gd.setCornerRadius(28);
                GradientDrawable rim2=new GradientDrawable(); rim2.setColor(Color.TRANSPARENT);
                rim2.setCornerRadius(28); rim2.setStroke(2,Color.argb(170,255,255,255));
                GradientDrawable spec2=new GradientDrawable(GradientDrawable.Orientation.TOP_BOTTOM,
                    new int[]{Color.argb(130,255,255,255),Color.argb(0,255,255,255)}); spec2.setCornerRadius(28);
                android.graphics.drawable.LayerDrawable tile=new android.graphics.drawable.LayerDrawable(
                    new android.graphics.drawable.Drawable[]{gd,spec2,rim2});
                tile.setLayerInset(1,2,2,2,55); icon.setBackground(tile); // 0.9.5 glossy glass tile
                cell.addView(icon,new LinearLayout.LayoutParams(110,110));
                TextView lb=mkText(a[0],13,Color.WHITE); lb.setGravity(Gravity.CENTER); cell.addView(lb);
                cell.setPadding(10,10,10,10);
                cell.setOnClickListener(new View.OnClickListener(){ public void onClick(View v){ onPhoneApp(a[0]); } });
                grid.addView(cell);
            }
        }};
        rebuild[0].run();
        search.addTextChangedListener(new android.text.TextWatcher(){
            public void afterTextChanged(android.text.Editable s){ rebuild[0].run(); }
            public void beforeTextChanged(CharSequence s,int a,int b,int c){}
            public void onTextChanged(CharSequence s,int a,int b,int c){}
        });
        // dock
        LinearLayout dock=new LinearLayout(this); dock.setOrientation(LinearLayout.HORIZONTAL); dock.setGravity(Gravity.CENTER);
        dock.setBackground(glass(70,120)); dock.setPadding(10,8,10,8);
        for(final String d:new String[]{"浏览器","地图","任务","设置"}){
            Button b=rowBtn(d); b.setOnClickListener(new View.OnClickListener(){ public void onClick(View v){ onPhoneApp(d); } });
            dock.addView(b);
        }
        subBody.addView(dock);
        Button close=rowBtn("收起手机（继续游戏）");
        close.setOnClickListener(new View.OnClickListener(){ public void onClick(View v){
            subScreen.setVisibility(View.GONE); paused=false; lowerPhone(); } });
        subBody.addView(close);
    }
    private void onPhoneApp(String name){
        if(name.equals("电话")){ showContacts(); }
        else if(name.equals("任务")){ showPhoneMissions(); }
        else if(name.equals("地图")){ showBigMap(); }
        else if(name.equals("浏览器")){ showPhoneBrowser(); }
        else if(name.equals("计算器")){ showPhoneCalc(); }
        else if(name.equals("设置")){ settingsFromGame=true; paused=true; showSettings(); }
        else if(name.equals("相机")){ toast("相机：占位功能（截图请用系统截屏）"); }
        else if(name.equals("仓库")){ showWarehouse(); }
    }
    private void showPhoneMissions(){
        openSub("📋 任务");
        subBody.addView(rowText("联系人发来的任务（点接取）"));
        for(final String[] m:MISSIONS){
            boolean done=save.completedMissions.contains(m[0]);
            LinearLayout row=new LinearLayout(this);
            row.addView(rowText(m[3]+"："+m[1]+" ¥"+m[4]+(done?" · 已完成":"")));
            Button b=rowBtn(done?"已完成":"接任务");
            b.setEnabled(!done);
            b.setOnClickListener(new View.OnClickListener(){ public void onClick(View v){
                save.activeMission=m[0]; save.save(); NativeBridge.nativeStartMission(m[0]);
                subScreen.setVisibility(View.GONE); paused=false; lowerPhone(); toast("已接任务："+m[1]); } });
            row.addView(b); subBody.addView(row);
        }
        Button back=rowBtn("返回手机桌面");
        back.setOnClickListener(new View.OnClickListener(){ public void onClick(View v){ showNovaPhone(); } });
        subBody.addView(back);
    }
    private void showPhoneBrowser(){
        openSub("🌐 浏览器");
        subBody.addView(rowText("输入网址，用系统浏览器打开："));
        final android.widget.EditText url=new android.widget.EditText(this);
        url.setHint("https://"); url.setTextColor(Color.WHITE); url.setHintTextColor(Color.argb(150,255,255,255));
        url.setBackground(glass(55,100)); url.setPadding(18,10,18,10);
        subBody.addView(url);
        Button go=rowBtn("打开");
        go.setOnClickListener(new View.OnClickListener(){ public void onClick(View v){
            String u=url.getText().toString().trim();
            if(u.length()==0) u="https://www.baidu.com";
            if(!u.startsWith("http")) u="https://"+u;
            try{ startActivity(new android.content.Intent(android.content.Intent.ACTION_VIEW,android.net.Uri.parse(u))); }
            catch(Exception e){ toast("打不开浏览器"); }
        }});
        subBody.addView(go);
        Button back=rowBtn("返回手机桌面");
        back.setOnClickListener(new View.OnClickListener(){ public void onClick(View v){ showNovaPhone(); } });
        subBody.addView(back);
    }
    private void showPhoneCalc(){
        openSub("🧮 计算器");
        final TextView disp=mkText("0",30,Color.WHITE); disp.setGravity(Gravity.RIGHT);
        disp.setBackground(glass(60,100)); disp.setPadding(18,12,18,12);
        subBody.addView(disp);
        final double[] acc={0}; final String[] op={""}; final boolean[] fresh={true};
        String[][] keys={{"7","8","9","÷"},{"4","5","6","×"},{"1","2","3","−"},{"0","C","=","+"}};
        for(String[] row:keys){
            LinearLayout lr=new LinearLayout(this);
            for(final String k:row){
                Button b=rowBtn(k); b.setLayoutParams(new LinearLayout.LayoutParams(110,70));
                b.setOnClickListener(new View.OnClickListener(){ public void onClick(View v){
                    String cur=disp.getText().toString();
                    if(k.equals("C")){ disp.setText("0"); acc[0]=0; op[0]=""; fresh[0]=true; return; }
                    if(k.equals("=")){
                        double cur2=0; try{ cur2=Double.parseDouble(cur); }catch(Exception ignored){}
                        double r=acc[0];
                        if(op[0].equals("+")) r=acc[0]+cur2; else if(op[0].equals("−")) r=acc[0]-cur2;
                        else if(op[0].equals("×")) r=acc[0]*cur2; else if(op[0].equals("÷")) r=cur2==0?0:acc[0]/cur2;
                        disp.setText(r==Math.floor(r)?String.valueOf((long)r):String.valueOf(r));
                        op[0]=""; fresh[0]=true; return;
                    }
                    if(k.equals("+")||k.equals("−")||k.equals("×")||k.equals("÷")){
                        try{ acc[0]=Double.parseDouble(cur); }catch(Exception ignored){}
                        op[0]=k; fresh[0]=true; return;
                    }
                    disp.setText(fresh[0]||cur.equals("0")?k:cur+k); fresh[0]=false;
                }});
                lr.addView(b);
            }
            subBody.addView(lr);
        }
        Button back=rowBtn("返回手机桌面");
        back.setOnClickListener(new View.OnClickListener(){ public void onClick(View v){ showNovaPhone(); } });
        subBody.addView(back);
    }
    // ---------- 0.9.3 big map ----------
    private FrameLayout mapScreen; private MapView mapView;
    private void buildMap(){
        mapScreen=new FrameLayout(this); mapScreen.setBackgroundColor(Color.argb(230,8,12,10));
        mapView=new MapView(this);
        mapView.listener=new MapView.OnWaypoint(){ public void onWaypoint(float wx,float wz){
            if(Float.isNaN(wx)){ // tap on existing pin = clear (0.9.4)
                save.hasWaypoint=false; save.save(); NativeBridge.nativeSetWaypoint(0,0,false);
                toast("航点已清除"); return;
            }
            save.waypointX=wx; save.waypointZ=wz; save.hasWaypoint=true; save.save();
            NativeBridge.nativeSetWaypoint(wx,wz,true);
            toast("航点已设：跟着青色光柱和箭头走");
        }};
        mapScreen.addView(mapView,new FrameLayout.LayoutParams(-1,-1));
        LinearLayout bar=new LinearLayout(this); bar.setOrientation(LinearLayout.HORIZONTAL);
        Button clr=rowBtn("清除航点");
        clr.setOnClickListener(new View.OnClickListener(){ public void onClick(View v){
            save.hasWaypoint=false; save.save(); NativeBridge.nativeSetWaypoint(0,0,false); mapView.wpSet=false; mapView.invalidate(); toast("航点已清除"); } });
        Button cls=rowBtn("关闭地图");
        cls.setOnClickListener(new View.OnClickListener(){ public void onClick(View v){
            mapScreen.setVisibility(View.GONE); paused=false; lowerPhone(); } });
        bar.addView(clr); bar.addView(cls);
        // 0.9.4: top-right corner so buttons never cover the map/pin (device screenshot)
        mapScreen.addView(bar,lp(-2,-2,Gravity.TOP|Gravity.RIGHT,0,10,12,0));
        mapScreen.setVisibility(View.GONE);
        root.addView(mapScreen,new FrameLayout.LayoutParams(-1,-1));
    }
    private void showBigMap(){
        if(true) return; // 0.9.9: map removed (more view area)
        if(!inGame) return;
        paused=true;
        subScreen.setVisibility(View.GONE);
        mapView.state=lastState;
        mapView.wpSet=save.hasWaypoint; mapView.wpWX=(float)save.waypointX; mapView.wpWZ=(float)save.waypointZ;
        mapScreen.setVisibility(View.VISIBLE);
        mapView.invalidate();
    }

    // ---------- bag ----------
    private void buildBag(){
        bagScreen=new FrameLayout(this); bagScreen.setBackgroundColor(Color.argb(170,0,0,0));
        bagScreen.setVisibility(View.GONE);
        root.addView(bagScreen,new FrameLayout.LayoutParams(-1,-1));
    }
    // 0.9.9 item names by id (mirrors native Crafting.h)
    private static final String[] ITEM_NAMES=new String[64];
    static{
        String[][] nm={{"1","草"},{"2","泥土"},{"3","石头"},{"4","原木"},{"5","树叶"},{"6","沙子"},{"7","木板"},{"8","玻璃"},{"9","砖块"},{"10","基岩"},
        {"11","木棍"},{"12","圆石"},{"13","沙砾"},{"14","砂岩"},{"15","石砖"},{"16","白羊毛"},{"17","红羊毛"},{"18","蓝羊毛"},{"19","黄羊毛"},{"20","绿羊毛"},
        {"21","混凝土"},{"22","水"},{"23","火把"},{"24","梯子"},{"25","栅栏"},{"26","木门"},{"27","煤矿"},{"28","铁矿"},{"29","金矿"},{"30","钻石矿"},
        {"31","工作台"},{"32","熔炉"},{"33","箱子"},{"34","床"},{"35","附魔台"},{"36","黑曜石"},{"37","花"},
        {"40","煤炭"},{"42","钻石"},{"43","铁锭"},{"44","金锭"},{"45","书"},{"46","猪肉"},{"47","牛肉"},{"48","腐肉"},{"49","骨头"},
        {"50","木镐"},{"51","石镐"},{"52","铁镐"},{"53","木斧"},{"54","石斧"},{"55","铁斧"},{"56","木锹"},{"57","石锹"},{"58","铁锹"},{"59","木剑"},{"60","石剑"},{"61","铁剑"}};
        for(String[] e:nm) ITEM_NAMES[Integer.parseInt(e[0])]=e[1];
    }
    private static String itemName(int id){ return id>=0&&id<64&&ITEM_NAMES[id]!=null?ITEM_NAMES[id]:"物品"+id; }
    private static final int[] PLACEABLE={1,2,3,4,5,6,7,8,9,12,13,14,15,16,17,18,19,20,21,22,23,24,25,26,27,28,29,30,31,32,33,34,35,36,37};
    // recipe labels + needTable flags, index-matched to native kRecipes
    private static final String[] RECIPES={
        "原木×1 → 木板×4","木板×2 → 木棍×4","木棍+煤炭 → 火把×4","木板×4 → 工作台","泥土+树叶 → 草","树叶×4 → 泥土",
        "沙子×4 → 砂岩","石头×4 → 石砖×4","沙子+沙砾+石头 → 混凝土×2","圆石×8 → 熔炉","木板×8 → 箱子","木板+白羊毛 → 床",
        "木棍×7 → 梯子×3","木板+木棍 → 栅栏×3","木板×6 → 木门","木板+树叶 → 书","石头+玻璃 → 黑曜石×2","黑曜石+书+钻石 → 附魔台",
        "白羊毛+花 → 红羊毛","白羊毛+花 → 蓝羊毛","白羊毛+花 → 黄羊毛","白羊毛+花 → 绿羊毛",
        "木板+木棍 → 木镐","圆石+木棍 → 石镐","铁锭+木棍 → 铁镐","木板+木棍 → 木斧","圆石+木棍 → 石斧","铁锭+木棍 → 铁斧",
        "木板+木棍 → 木锹","圆石+木棍 → 石锹","铁锭+木棍 → 铁锹","木板+木棍 → 木剑","圆石+木棍 → 石剑","铁锭+木棍 → 铁剑"};
    private static final boolean[] RECIPE_TABLE={false,false,false,false,false,false,true,true,true,true,true,true,true,true,true,true,true,true,false,false,false,false,true,true,true,true,true,true,true,true,true,true,true,true};
    private static final String[] SMELTS={"沙子 → 玻璃","铁矿 → 铁锭","金矿 → 金锭","圆石 → 石头","泥土 → 砖块","原木 → 煤炭"};
    private static final String[] ENCH_NAMES={"无","效率","锋利","保护","耐久","时运"};
    private void bagAction(final String act){
        NativeBridge.nativeAction(act);
        ui.postDelayed(new Runnable(){ public void run(){ if(bagScreen.getVisibility()==View.VISIBLE) showBag(); } },150);
    }
    private void buildMinecraftBag(LinearLayout col){
        JSONObject st=lastState;
        boolean creative=st!=null&&st.optInt("gameMode",0)==1;
        JSONArray inv=st!=null?st.optJSONArray("blockInv"):null;
        JSONArray dur=st!=null?st.optJSONArray("toolDur"):null;
        JSONArray ench=st!=null?st.optJSONArray("ench"):null;
        int sel=st!=null?st.optInt("selBlock",7):7;
        int curTool=st!=null?st.optInt("curTool",0):0;
        // --- blocks ---
        col.addView(rowText("方块（点选后用放置键搭，最高64格；"+(creative?"创造模式无限":"生存按数量消耗")+"）："));
        LinearLayout brow=new LinearLayout(this); brow.setOrientation(LinearLayout.VERTICAL);
        LinearLayout curRow=null;
        for(int i=0;i<PLACEABLE.length;i++){
            if(i%6==0){ curRow=new LinearLayout(this); brow.addView(curRow); }
            final int id=PLACEABLE[i];
            int cnt=inv!=null?inv.optInt(id,0):0;
            Button bb=rowBtn(itemName(id)+(creative?"":"×"+cnt)+(id==sel?" ✓":""));
            bb.setOnClickListener(new View.OnClickListener(){ public void onClick(View v){
                NativeBridge.nativeAction("selBlock"+id); toast("已选："+itemName(id)); bagAction("noop"); } });
            curRow.addView(bb);
        }
        col.addView(brow);
        // --- tools ---
        col.addView(rowText("工具（点选装备，挖矿/打怪用；当前："+(curTool==0?"徒手":itemName(curTool))+"）："));
        LinearLayout trow=new LinearLayout(this); trow.setOrientation(LinearLayout.VERTICAL);
        LinearLayout tcur=null;
        for(int id=50;id<=61;id++){
            if((id-50)%4==0){ tcur=new LinearLayout(this); trow.addView(tcur); }
            final int tid=id;
            int cnt=inv!=null?inv.optInt(id,0):0;
            if(!creative&&cnt<=0) continue;
            int d=dur!=null?dur.optInt(id,0):0;
            String en=""; if(ench!=null){ JSONArray e=ench.optJSONArray(id); if(e!=null&&e.optInt(0)>0) en=" ["+ENCH_NAMES[e.optInt(0)]+e.optInt(1)+"]"; }
            Button bb=rowBtn(itemName(id)+(creative?"":" 耐久"+d)+en+(id==curTool?" ✓":""));
            bb.setOnClickListener(new View.OnClickListener(){ public void onClick(View v){ bagAction("tool"+tid); } });
            tcur.addView(bb);
        }
        Button hand=rowBtn("徒手"); hand.setOnClickListener(new View.OnClickListener(){ public void onClick(View v){ bagAction("tool0"); } });
        trow.addView(hand); col.addView(trow);
        // --- food ---
        if(!creative){
            LinearLayout frow=new LinearLayout(this);
            for(final int fid:new int[]{46,47,48}){
                int cnt=inv!=null?inv.optInt(fid,0):0; if(cnt<=0) continue;
                Button bb=rowBtn("吃"+itemName(fid)+"×"+cnt);
                bb.setOnClickListener(new View.OnClickListener(){ public void onClick(View v){ bagAction("eat"+fid); } });
                frow.addView(bb);
            }
            if(frow.getChildCount()>0){ col.addView(rowText("食物（饥饿 "+Math.round(st!=null?st.optDouble("hunger",100):100)+"）：")); col.addView(frow); }
        }
        // --- crafting ---
        boolean nearTable=st!=null&&st.optInt("nearTable")==1;
        col.addView(rowText("合成"+(creative?"（创造模式免工作台）":(nearTable?"（在工作台旁）":"（高级配方需要靠近工作台）"))+"："));
        LinearLayout crow=new LinearLayout(this); crow.setOrientation(LinearLayout.VERTICAL);
        LinearLayout ccur=null;
        for(int i=0;i<RECIPES.length;i++){
            if(i%2==0){ ccur=new LinearLayout(this); crow.addView(ccur); }
            final int ri=i;
            Button bb=rowBtn(RECIPES[i]+(RECIPE_TABLE[i]&&!nearTable&&!creative?"（需工作台）":""));
            bb.setOnClickListener(new View.OnClickListener(){ public void onClick(View v){ bagAction("craft"+ri); } });
            ccur.addView(bb);
        }
        col.addView(crow);
        // --- smelting ---
        boolean nearFurnace=st!=null&&st.optInt("nearFurnace")==1;
        col.addView(rowText("熔炉烧制"+(creative?"（创造模式免熔炉）":(nearFurnace?"（在熔炉旁）":"（需要靠近熔炉）"))+"："));
        LinearLayout srow=new LinearLayout(this); srow.setOrientation(LinearLayout.VERTICAL);
        LinearLayout scur=null;
        for(int i=0;i<SMELTS.length;i++){
            if(i%3==0){ scur=new LinearLayout(this); srow.addView(scur); }
            final int si=i;
            Button bb=rowBtn(SMELTS[i]);
            bb.setOnClickListener(new View.OnClickListener(){ public void onClick(View v){ bagAction("smelt"+si); } });
            scur.addView(bb);
        }
        col.addView(srow);
        // --- enchanting ---
        boolean nearEnchant=st!=null&&st.optInt("nearEnchant")==1;
        int lvl=st!=null?st.optInt("xpLevel",0):0;
        col.addView(rowText("附魔（经验等级 "+lvl+(creative?"，创造免费":(nearEnchant?"，在附魔台旁":"，需要靠近附魔台"))+"）："));
        if(nearEnchant||creative){
            LinearLayout erow=new LinearLayout(this); erow.setOrientation(LinearLayout.VERTICAL);
            for(int id=50;id<=61;id++){
                int cnt=inv!=null?inv.optInt(id,0):0; if(!creative&&cnt<=0) continue;
                final int tid=id;
                int kind=(id<=52)?0:(id<=55)?1:(id<=58)?2:3;
                int[] opts=kind==0?new int[]{1,5,4}:(kind==1?new int[]{1,2,4}:(kind==2?new int[]{1,4,3}:new int[]{2,3,4}));
                LinearLayout r=new LinearLayout(this);
                r.addView(rowText(itemName(id)+"："));
                for(int o=0;o<3;o++) for(int L=1;L<=3;L++){
                    final int oo=o, LL=L;
                    Button bb=rowBtn(ENCH_NAMES[opts[o]]+L+(creative?"":"("+L+"级)"));
                    bb.setOnClickListener(new View.OnClickListener(){ public void onClick(View v){ bagAction("enchant"+tid+"_"+oo+"_"+LL); } });
                    r.addView(bb);
                }
                erow.addView(r);
            }
            col.addView(erow);
        }
        // --- chest ---
        boolean nearChest=st!=null&&st.optInt("nearChest")==1;
        if(nearChest||creative){
            JSONArray ch=st!=null?st.optJSONArray("chestInv"):null;
            col.addView(rowText("箱子（点存入/取出，每次16个）："));
            LinearLayout chrow=new LinearLayout(this); chrow.setOrientation(LinearLayout.VERTICAL);
            for(int id=1;id<64;id++){
                int have=inv!=null?inv.optInt(id,0):0; int stored=ch!=null?ch.optInt(id,0):0;
                if(have<=0&&stored<=0) continue;
                final int cid=id;
                LinearLayout r=new LinearLayout(this);
                r.addView(rowText(itemName(id)+" 身上"+have+" 箱中"+stored));
                Button put=rowBtn("存入"); put.setOnClickListener(new View.OnClickListener(){ public void onClick(View v){ bagAction("chestPut"+cid); } });
                Button take=rowBtn("取出"); take.setOnClickListener(new View.OnClickListener(){ public void onClick(View v){ bagAction("chestTake"+cid); } });
                r.addView(put); r.addView(take); chrow.addView(r);
            }
            col.addView(chrow);
        }
        // --- bed ---
        if(st!=null&&st.optInt("nearBed")==1){
            Button sleep=rowBtn("睡觉（设为重生点）");
            sleep.setOnClickListener(new View.OnClickListener(){ public void onClick(View v){ bagAction("sleep"); toast("重生点已设在床边"); } });
            col.addView(sleep);
        }
    }
    private void showBag(){
        if(!inGame) return;
        paused=true;
        pullNativeToSave();
        bagScreen.removeAllViews();
        // 0.9.3 Arena-Breakout-style split: LEFT character + gear, RIGHT grid.
        LinearLayout split=new LinearLayout(this); split.setOrientation(LinearLayout.HORIZONTAL); split.setPadding(20,16,20,16);
        split.setBackground(glass(80,120));
        LinearLayout left=new LinearLayout(this); left.setOrientation(LinearLayout.VERTICAL); left.setGravity(Gravity.CENTER_HORIZONTAL);
        CharacterView cv=new CharacterView(this);
        cv.weaponId=lastState!=null?lastState.optString("weapon","m4a1"):"m4a1";
        cv.armor=lastState!=null?lastState.optInt("armor",50):50;
        left.addView(cv,new LinearLayout.LayoutParams(340,520));
        String wid=cv.weaponId;
        left.addView(rowText("主武器："+weaponName(wid)));
        left.addView(rowText("副武器：手枪"));
        left.addView(rowText("护甲："+cv.armor+" · 头盔：帽子"));
        left.addView(rowText("背包："+save.warehouseCells()+"/64 格"));
        split.addView(left);
        LinearLayout col=new LinearLayout(this); col.setOrientation(LinearLayout.VERTICAL); col.setPadding(16,0,0,0);
        TextView t=mkText("背包（本局战利品已同步到仓库）· 仓库 "+save.warehouseCells()+"/64 格",17,Color.WHITE);
        col.addView(t);
        col.addView(buildGrid(save.warehouse,8,8,true));
        TextView med=mkText("药品：绷带×"+save.meds.getOrDefault("bandage",0)+" 止痛×"+save.meds.getOrDefault("painkiller",0)+" 手术×"+save.meds.getOrDefault("surgery",0)+" 医疗包×"+save.meds.getOrDefault("medkit",0),13,Color.WHITE);
        col.addView(med);
        col.addView(rowText("点物品可丢弃（丢弃会扔到地上，可捡回）"));
        // 0.9.9 Minecraft UI: blocks / tools / crafting / smelting / enchanting / food / chest
        buildMinecraftBag(col);
        Button close=mkBtn("关闭",16);
        close.setOnClickListener(new View.OnClickListener(){ public void onClick(View v){ bagScreen.setVisibility(View.GONE); paused=false; } });
        col.addView(close);
        split.addView(col);
        bagScreen.addView(split,lp(-2,-2,Gravity.CENTER,0,0,0,0));
        bagScreen.setVisibility(View.VISIBLE);
    }

    // ---------- layout editor ----------
    private FrameLayout editArea; private TextView editSelName; private SeekBar editSize, editOpacity;
    private JSONObject editLayout=null;
    private void buildLayoutEditor(){
        layoutScreen=new FrameLayout(this); layoutScreen.setBackgroundColor(Color.argb(200,10,13,10));
        editArea=new FrameLayout(this); layoutScreen.addView(editArea,new FrameLayout.LayoutParams(-1,-1));
        LinearLayout panel=new LinearLayout(this); panel.setOrientation(LinearLayout.VERTICAL); panel.setPadding(20,14,20,14);
        panel.setBackground(glass(90,130));
        panel.addView(mkText("编辑按键布局（拖动按键，滑杆调大小/透明度）",16,Color.WHITE));
        editSelName=mkText("未选中按键",13,Color.rgb(255,233,168)); panel.addView(editSelName);
        editSize=new SeekBar(this); editSize.setMax(90); editSize.setProgress(30); panel.addView(editSize);
        editOpacity=new SeekBar(this); editOpacity.setMax(70); editOpacity.setProgress(70); panel.addView(editOpacity);
        LinearLayout row=new LinearLayout(this);
        Button sv=mkBtn("保存布局",14); sv.setOnClickListener(new View.OnClickListener(){ public void onClick(View v){
            layoutObj=editLayout; save.buttonLayoutJson=editLayout.toString(); save.save(); applyLayout(); toast("布局已保存（更新保留）"); } });
        Button bk=mkBtn("返回设置",14); bk.setOnClickListener(new View.OnClickListener(){ public void onClick(View v){ layoutScreen.setVisibility(View.GONE); showSettings(); } });
        row.addView(sv); row.addView(bk); panel.addView(row);
        layoutScreen.addView(panel,lp(560,-2,Gravity.CENTER,0,0,0,0));
        editSize.setOnSeekBarChangeListener(new SeekBar.OnSeekBarChangeListener(){
            public void onProgressChanged(SeekBar s,int p,boolean u){ if(editSel!=null&&editLayout!=null){ try{ editLayout.getJSONObject(editSel).put("scale",0.7+p/100.0); renderEditArea(); }catch(Exception ignored){} } }
            public void onStartTrackingTouch(SeekBar s){} public void onStopTrackingTouch(SeekBar s){}
        });
        editOpacity.setOnSeekBarChangeListener(new SeekBar.OnSeekBarChangeListener(){
            public void onProgressChanged(SeekBar s,int p,boolean u){ if(editSel!=null&&editLayout!=null){ try{ editLayout.getJSONObject(editSel).put("opacity",0.3+p/100.0); renderEditArea(); }catch(Exception ignored){} } }
            public void onStartTrackingTouch(SeekBar s){} public void onStopTrackingTouch(SeekBar s){}
        });
        layoutScreen.setVisibility(View.GONE);
        root.addView(layoutScreen,new FrameLayout.LayoutParams(-1,-1));
    }
    private void openLayoutEditor(){
        try{ editLayout=new JSONObject(getLayout().toString()); }catch(Exception e){ editLayout=defaultLayout(); }
        subScreen.setVisibility(View.GONE); layoutScreen.setVisibility(View.VISIBLE); renderEditArea();
    }
    private void renderEditArea(){
        editArea.removeAllViews();
        int W=getResources().getDisplayMetrics().widthPixels, H=getResources().getDisplayMetrics().heightPixels;
        if(W<=0){ W=2340; H=1080; }
        String[] keys={"joy","btnFire","btnAds","btnJump","btnDoor","btnCar","btnLoot","btnReload","btnSwap","btnMed","btnView","btnBag","btnPause","btnSettings","btnPhone","btnGas","btnBrake","btnLeft","btnRight","btnHand","btnPlace","btnDig"};
        for(final String k:keys){
            JSONObject v=editLayout.optJSONObject(k); if(v==null) continue;
            Button b=mkBtn(k,11);
            int sz=(int)(dp(60)*v.optDouble("scale",1));
            FrameLayout.LayoutParams p=new FrameLayout.LayoutParams(sz,sz); p.gravity=Gravity.TOP|Gravity.LEFT;
            p.leftMargin=(int)(v.optDouble("x",50)/100*W)-sz/2; p.topMargin=(int)(v.optDouble("y",50)/100*H)-sz/2;
            b.setLayoutParams(p); b.setAlpha((float)v.optDouble("opacity",1));
            b.setOnTouchListener(new View.OnTouchListener(){
                float ox,oy;
                public boolean onTouch(View view,MotionEvent e){
                    if(e.getActionMasked()==MotionEvent.ACTION_DOWN){ editSel=k; editSelName.setText("已选中："+k); ox=e.getRawX(); oy=e.getRawY(); return true; }
                    if(e.getActionMasked()==MotionEvent.ACTION_MOVE){
                        int WW=getResources().getDisplayMetrics().widthPixels, HH=getResources().getDisplayMetrics().heightPixels;
                        try{
                            JSONObject vv=editLayout.getJSONObject(k);
                            double nx=vv.optDouble("x",50)+(e.getRawX()-ox)/WW*100;
                            double ny=vv.optDouble("y",50)+(e.getRawY()-oy)/HH*100;
                            vv.put("x",Math.max(2,Math.min(98,nx))); vv.put("y",Math.max(2,Math.min(98,ny)));
                        }catch(Exception ignored){}
                        ox=e.getRawX(); oy=e.getRawY(); renderEditArea(); return true;
                    }
                    return true;
                }
            });
            editArea.addView(b);
        }
    }

    // ---------- auto update ----------
    private void checkUpdate(final boolean manual){
        new Thread(new Runnable(){ public void run(){
            try{
                HttpURLConnection c=(HttpURLConnection)new URL(save.updateUrl).openConnection();
                c.setConnectTimeout(6000); c.setReadTimeout(6000);
                BufferedReader br=new BufferedReader(new InputStreamReader(c.getInputStream(),"UTF-8"));
                StringBuilder sb=new StringBuilder(); String line; while((line=br.readLine())!=null) sb.append(line);
                br.close();
                JSONObject o=new JSONObject(sb.toString());
                final int vc=o.optInt("versionCode",0);
                final String ver=o.optString("version","");
                final String apk=o.optString("apkUrl","");
                final String log=o.optString("changelog","");
                ui.post(new Runnable(){ public void run(){
                    if(vc>VERSION_CODE){
                        new AlertDialog.Builder(MainActivity.this)
                            .setTitle("发现新版本 v"+ver)
                            .setMessage(log.length()>0?log:"有新版本可用，是否下载更新？")
                            .setPositiveButton("下载更新",new android.content.DialogInterface.OnClickListener(){ public void onClick(android.content.DialogInterface d,int w){
                                try{ startActivity(new Intent(Intent.ACTION_VIEW,Uri.parse(apk))); }catch(Exception e){ toast("打开下载链接失败"); } } })
                            .setNegativeButton("以后再说",null).show();
                    } else if(manual) toast("已经是最新版本 v"+VERSION);
                }});
            }catch(Exception e){
                if(manual) ui.post(new Runnable(){ public void run(){ toast("检查更新失败（更新服务器未配置或无网络）"); } });
            }
        }}).start();
    }
}
