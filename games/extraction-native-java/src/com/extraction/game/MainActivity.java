package com.extraction.game;

import android.app.Activity;
import android.app.AlertDialog;
import android.content.Intent;
import android.graphics.Color;
import android.graphics.drawable.GradientDrawable;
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
import android.widget.Button;
import android.widget.CheckBox;
import android.widget.EditText;
import android.widget.FrameLayout;
import android.widget.GridLayout;
import android.widget.LinearLayout;
import android.widget.ProgressBar;
import android.widget.ScrollView;
import android.widget.SeekBar;
import android.widget.TextView;
import android.widget.Toast;
import com.extraction.game.engine.GameRenderer;
import org.json.JSONObject;
import java.io.BufferedReader;
import java.io.InputStreamReader;
import java.net.HttpURLConnection;
import java.net.URL;
import java.util.HashMap;
import java.util.Map;

/** Native GTA-like open world. No WebView. Custom OpenGL ES engine in engine/ package. */
public class MainActivity extends Activity {
    public static final String VERSION="0.4.0"; public static final int VERSION_CODE=4;
    private SaveManager save;
    private GLSurfaceView glView;
    private GameRenderer renderer;
    private FrameLayout root, hud, homeScreen, subScreen, loadingScreen, bagScreen, pauseScreen, layoutScreen;
    private LinearLayout subBody;
    private TextView subTitle, hudHp, hudInfo, hudWeapon, hudPrompt, hudMission, hudStars, hudSpeed, hudFps, homeStats, loadTip;
    private ProgressBar loadBar;
    private MinimapView minimap;
    private JoystickView joystick;
    private final Map<String,Button> touchBtns=new HashMap<>();
    private final Handler ui=new Handler(Looper.getMainLooper());
    private boolean inGame=false;
    private String editSel=null;
    private JSONObject layoutObj=null;

    // ---------- helpers ----------
    private GradientDrawable glass(int alpha,int stroke){
        GradientDrawable d=new GradientDrawable();
        d.setColor(Color.argb(alpha,255,255,255)); d.setCornerRadius(36);
        d.setStroke(2,Color.argb(stroke,255,255,255)); return d;
    }
    private Button mkBtn(String text,int textSize){
        Button b=new Button(this); b.setText(text); b.setTextColor(Color.WHITE); b.setTextSize(textSize);
        b.setBackground(glass(55,110)); b.setAllCaps(false); return b;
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

    @Override protected void onCreate(Bundle savedInstanceState){
        super.onCreate(savedInstanceState);
        requestWindowFeature(Window.FEATURE_NO_TITLE);
        getWindow().setFlags(WindowManager.LayoutParams.FLAG_FULLSCREEN,WindowManager.LayoutParams.FLAG_FULLSCREEN);
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        if(Build.VERSION.SDK_INT>=28){
            WindowManager.LayoutParams lp=getWindow().getAttributes();
            lp.layoutInDisplayCutoutMode=WindowManager.LayoutParams.LAYOUT_IN_DISPLAY_CUTOUT_MODE_SHORT_EDGES;
            getWindow().setAttributes(lp);
        }
        save=new SaveManager(this);
        renderer=new GameRenderer();
        renderer.save=save; renderer.quality=save.quality;
        renderer.listener=new GameRenderer.Listener(){
            public void onMessage(final String msg){ ui.post(new Runnable(){ public void run(){ toast(msg); } }); }
            public void onMissionComplete(String id,int reward){ }
            public void onPlayerDown(){ }
        };
        root=new FrameLayout(this);
        glView=new GLSurfaceView(this);
        glView.setEGLContextClientVersion(2);
        glView.setRenderer(renderer);
        glView.setRenderMode(GLSurfaceView.RENDERMODE_CONTINUOUSLY);
        root.addView(glView,new FrameLayout.LayoutParams(-1,-1));
        // look touch on GL surface (right side drag)
        glView.setOnTouchListener(new View.OnTouchListener(){
            float lx=-1,ly=-1;
            public boolean onTouch(View v,MotionEvent e){
                if(!inGame||renderer.paused) return false;
                if(e.getActionMasked()==MotionEvent.ACTION_DOWN){ lx=e.getX(); ly=e.getY(); return true; }
                if(e.getActionMasked()==MotionEvent.ACTION_MOVE&&lx>=0){
                    renderer.lookDX+=(e.getX()-lx); renderer.lookDY+=(e.getY()-ly); lx=e.getX(); ly=e.getY(); return true; }
                if(e.getActionMasked()==MotionEvent.ACTION_UP){ lx=-1; return true; }
                return false;
            }
        });
        buildHud(); buildHome(); buildSub(); buildLoading(); buildBag(); buildPause(); buildLayoutEditor();
        setContentView(root);
        hideBars();
        showHome();
        ui.post(hudLoop);
        checkUpdate(false);
    }
    @Override protected void onPause(){ super.onPause(); glView.onPause(); if(renderer!=null) renderer.savePosition(); if(save!=null) save.save(); }
    @Override protected void onResume(){ super.onResume(); glView.onResume(); hideBars(); }
    @Override public void onBackPressed(){ if(inGame) pauseGame(); else super.onBackPressed(); }
    @Override public boolean onKeyDown(int code,KeyEvent e){
        switch(code){
            case KeyEvent.KEYCODE_W: renderer.keyFwd=true; return true;
            case KeyEvent.KEYCODE_S: renderer.keyBack=true; return true;
            case KeyEvent.KEYCODE_A: renderer.keyLeft=true; return true;
            case KeyEvent.KEYCODE_D: renderer.keyRight=true; return true;
            case KeyEvent.KEYCODE_SHIFT_LEFT: case KeyEvent.KEYCODE_SHIFT_RIGHT: renderer.sprintKey=true; return true;
            case KeyEvent.KEYCODE_SPACE: if(renderer.inVehicle!=null) renderer.handbrake=true; else renderer.jumpKey=true; return true;
            case KeyEvent.KEYCODE_E: renderer.toggleDoor(); return true;
            case KeyEvent.KEYCODE_F: renderer.toggleVehicle(); return true;
            case KeyEvent.KEYCODE_R: renderer.doReload(); return true;
            case KeyEvent.KEYCODE_H: renderer.useMed(); return true;
            case KeyEvent.KEYCODE_1: renderer.switchSlot(0); return true;
            case KeyEvent.KEYCODE_2: renderer.switchSlot(1); return true;
            case KeyEvent.KEYCODE_3: renderer.switchSlot(2); return true;
            case KeyEvent.KEYCODE_TAB: showBag(); return true;
            case KeyEvent.KEYCODE_ESCAPE: pauseGame(); return true;
        }
        return super.onKeyDown(code,e);
    }
    @Override public boolean onKeyUp(int code,KeyEvent e){
        switch(code){
            case KeyEvent.KEYCODE_W: renderer.keyFwd=false; return true;
            case KeyEvent.KEYCODE_S: renderer.keyBack=false; return true;
            case KeyEvent.KEYCODE_A: renderer.keyLeft=false; return true;
            case KeyEvent.KEYCODE_D: renderer.keyRight=false; return true;
            case KeyEvent.KEYCODE_SHIFT_LEFT: case KeyEvent.KEYCODE_SHIFT_RIGHT: renderer.sprintKey=false; return true;
            case KeyEvent.KEYCODE_SPACE: renderer.handbrake=false; return true;
        }
        return super.onKeyUp(code,e);
    }

    // ---------- HUD ----------
    private FrameLayout.LayoutParams lp(int w,int h,int grav,int l,int t,int r,int b){
        FrameLayout.LayoutParams p=new FrameLayout.LayoutParams(w,h); p.gravity=grav; p.setMargins(l,t,r,b); return p;
    }
    private void buildHud(){
        hud=new FrameLayout(this); hud.setVisibility(View.GONE);
        minimap=new MinimapView(this); minimap.renderer=renderer;
        hud.addView(minimap,lp(220,220,Gravity.TOP|Gravity.LEFT,14,14,0,0));
        hudHp=mkText("",13,Color.WHITE); hudHp.setBackground(glass(60,100)); hudHp.setPadding(14,8,14,8);
        hud.addView(hudHp,lp(-2,-2,Gravity.LEFT|Gravity.BOTTOM,14,0,0,190));
        hudInfo=mkText("",13,Color.WHITE); hudInfo.setBackground(glass(60,100)); hudInfo.setPadding(14,8,14,8);
        hud.addView(hudInfo,lp(-2,-2,Gravity.TOP|Gravity.RIGHT,0,14,14,0));
        hudWeapon=mkText("",14,Color.rgb(255,233,168)); hudWeapon.setBackground(glass(60,100)); hudWeapon.setPadding(16,8,16,8); hudWeapon.setGravity(Gravity.CENTER);
        hud.addView(hudWeapon,lp(-2,-2,Gravity.BOTTOM|Gravity.CENTER_HORIZONTAL,0,0,0,14));
        hudPrompt=mkText("",14,Color.WHITE); hudPrompt.setBackground(glass(70,120)); hudPrompt.setPadding(16,8,16,8);
        hud.addView(hudPrompt,lp(-2,-2,Gravity.BOTTOM|Gravity.CENTER_HORIZONTAL,0,0,0,120));
        hudMission=mkText("",13,Color.rgb(255,233,168)); hudMission.setBackground(glass(60,100)); hudMission.setPadding(14,8,14,8);
        hud.addView(hudMission,lp(-2,-2,Gravity.TOP|Gravity.CENTER_HORIZONTAL,0,14,0,0));
        hudStars=mkText("",18,Color.rgb(255,210,60)); hudStars.setPadding(8,4,8,4);
        hud.addView(hudStars,lp(-2,-2,Gravity.TOP|Gravity.RIGHT,0,70,18,0));
        hudSpeed=mkText("",16,Color.WHITE); hudSpeed.setBackground(glass(60,100)); hudSpeed.setPadding(14,8,14,8);
        hud.addView(hudSpeed,lp(-2,-2,Gravity.BOTTOM|Gravity.RIGHT,0,0,18,170));
        hudFps=mkText("",12,Color.rgb(160,255,160));
        hud.addView(hudFps,lp(-2,-2,Gravity.TOP|Gravity.LEFT,240,16,0,0));
        joystick=new JoystickView(this);
        hud.addView(joystick,lp(150,150,Gravity.LEFT|Gravity.BOTTOM,24,0,0,24));
        addTouchBtn("btnFire","开火",100,Color.argb(90,200,60,60));
        addTouchBtn("btnAds","开镜",66,0);
        addTouchBtn("btnJump","跳",66,0);
        addTouchBtn("btnDoor","开门",66,Color.argb(90,60,170,110));
        addTouchBtn("btnCar","上车",66,Color.argb(90,70,110,200));
        addTouchBtn("btnLoot","搜刮",60,0);
        addTouchBtn("btnReload","换弹",60,0);
        addTouchBtn("btnSwap","切枪",60,0);
        addTouchBtn("btnMed","医疗",60,0);
        addTouchBtn("btnBag","背包",58,0);
        addTouchBtn("btnPause","暂停",54,0);
        addTouchBtn("btnGas","油门",92,Color.argb(90,60,170,110));
        addTouchBtn("btnBrake","刹车",76,Color.argb(90,200,60,60));
        addTouchBtn("btnLeft","◀",76,0);
        addTouchBtn("btnRight","▶",76,0);
        addTouchBtn("btnHand","手刹",64,0);
        applyLayout();
        root.addView(hud,new FrameLayout.LayoutParams(-1,-1));
    }
    private void addTouchBtn(final String id,String label,int size,int bgColor){
        Button b=mkBtn(label,13);
        if(bgColor!=0){ GradientDrawable d=new GradientDrawable(); d.setColor(bgColor); d.setCornerRadius(999); d.setStroke(2,Color.argb(140,255,255,255)); b.setBackground(d); }
        else { GradientDrawable d=glass(55,110); d.setCornerRadius(999); b.setBackground(d); }
        b.setTag(id);
        b.setOnTouchListener(new View.OnTouchListener(){
            public boolean onTouch(View v,MotionEvent e){
                boolean down=e.getActionMasked()==MotionEvent.ACTION_DOWN;
                boolean up=e.getActionMasked()==MotionEvent.ACTION_UP||e.getActionMasked()==MotionEvent.ACTION_CANCEL;
                if(!down&&!up) return true;
                if(id.equals("btnFire")) renderer.firing=down;
                else if(id.equals("btnGas")) renderer.gas=down;
                else if(id.equals("btnBrake")) renderer.brake=down;
                else if(id.equals("btnLeft")) renderer.steerL=down;
                else if(id.equals("btnRight")) renderer.steerR=down;
                else if(id.equals("btnHand")) renderer.handbrake=down;
                else if(down){
                    if(id.equals("btnAds")) renderer.ads=!renderer.ads;
                    else if(id.equals("btnJump")) renderer.jumpKey=true;
                    else if(id.equals("btnDoor")) renderer.toggleDoor();
                    else if(id.equals("btnCar")) renderer.toggleVehicle();
                    else if(id.equals("btnLoot")) renderer.interactLoot();
                    else if(id.equals("btnReload")) renderer.doReload();
                    else if(id.equals("btnSwap")) renderer.switchSlot((renderer.slot+1)%3);
                    else if(id.equals("btnMed")) renderer.useMed();
                    else if(id.equals("btnBag")) showBag();
                    else if(id.equals("btnPause")) pauseGame();
                }
                return true;
            }
        });
        touchBtns.put(id,b);
        hud.addView(b,lp(size,size,Gravity.TOP|Gravity.LEFT,0,0,0,0));
    }
    private JSONObject defaultLayout(){
        try{
            JSONObject o=new JSONObject();
            putL(o,"joy",12,78,1,1); putL(o,"btnFire",90,68,1,1); putL(o,"btnAds",78,60,1,1); putL(o,"btnJump",79,86,1,1);
            putL(o,"btnDoor",91,44,1,1); putL(o,"btnCar",82,42,1,1); putL(o,"btnLoot",91,28,1,1); putL(o,"btnReload",82,26,1,1);
            putL(o,"btnSwap",92,14,1,1); putL(o,"btnMed",83,13,1,1); putL(o,"btnBag",72,14,1,1); putL(o,"btnPause",62,9,1,1);
            putL(o,"btnGas",90,72,1,1); putL(o,"btnBrake",79,74,1,1); putL(o,"btnLeft",12,74,1,1); putL(o,"btnRight",24,74,1,1); putL(o,"btnHand",90,52,1,1);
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
        return layoutObj;
    }
    private void applyLayout(){
        JSONObject L=getLayout();
        int W=getResources().getDisplayMetrics().widthPixels, H=getResources().getDisplayMetrics().heightPixels;
        if(W<=0){ W=2340; H=1080; }
        // joystick
        try{
            JSONObject j=L.optJSONObject("joy");
            if(j!=null){ FrameLayout.LayoutParams p=(FrameLayout.LayoutParams)joystick.getLayoutParams();
                p.gravity=Gravity.TOP|Gravity.LEFT; p.leftMargin=(int)(j.optDouble("x",12)/100*W)-75; p.topMargin=(int)(j.optDouble("y",78)/100*H)-75;
                p.width=(int)(150*j.optDouble("scale",1)); p.height=p.width; joystick.setAlpha((float)j.optDouble("opacity",1)); joystick.setLayoutParams(p); }
        }catch(Exception ignored){}
        for(Map.Entry<String,Button> e:touchBtns.entrySet()){
            JSONObject v=L.optJSONObject(e.getKey()); if(v==null) continue;
            Button b=e.getValue();
            int base=b.getLayoutParams()!=null?b.getLayoutParams().width:66; if(base<=0) base=66;
            // store base size in tag2 via content description first time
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
        boolean driving=renderer!=null&&renderer.inVehicle!=null;
        String[] foot={"btnFire","btnAds","btnJump","btnDoor","btnLoot","btnReload","btnSwap","btnMed"};
        String[] car={"btnGas","btnBrake","btnLeft","btnRight","btnHand"};
        for(String k:foot){ Button b=touchBtns.get(k); if(b!=null) b.setVisibility(driving?View.GONE:View.VISIBLE); }
        for(String k:car){ Button b=touchBtns.get(k); if(b!=null) b.setVisibility(driving?View.VISIBLE:View.GONE); }
        Button carBtn=touchBtns.get("btnCar"); if(carBtn!=null) carBtn.setText(driving?"下车":"上车");
        if(joystick!=null) joystick.setVisibility(driving?View.GONE:View.VISIBLE);
        if(hudSpeed!=null) hudSpeed.setVisibility(driving?View.VISIBLE:View.GONE);
    }
    private final Runnable hudLoop=new Runnable(){
        public void run(){
            if(inGame&&renderer!=null){
                renderer.joyX=joystick.dx; renderer.joyY=joystick.dy;
                hudHp.setText("生命 "+Math.max(0,(int)renderer.hp)+" · 护甲 "+(int)renderer.armorDur+" · 体力 "+(int)renderer.stam
                    +(renderer.bleed?" · 🩸出血":"")+(renderer.fracture?" · 🦴骨折":"")+(renderer.pain>0?" · 疼痛":""));
                hudInfo.setText("科恩币 ¥"+save.currency+"\n背包 "+renderer.bagCells()+"/"+(renderer.bagCols*renderer.bagRows)+"格 · ¥"+renderer.bagValue());
                String wid=renderer.slots[renderer.slot];
                hudWeapon.setText(GameRenderer.weaponName(wid)+"\n"+("knife".equals(wid)?"—":renderer.mag[renderer.slot]+" / "+renderer.reserve[renderer.slot])+(renderer.reloadT>0?" 换弹中…":""));
                hudPrompt.setText(renderer.promptText); hudPrompt.setVisibility(renderer.promptText.length()>0?View.VISIBLE:View.GONE);
                String mt=renderer.missionText(); hudMission.setText(mt); hudMission.setVisibility(mt.length()>0?View.VISIBLE:View.GONE);
                StringBuilder stars=new StringBuilder(); for(int i=0;i<3;i++) stars.append(i<renderer.wanted?"★":"☆");
                hudStars.setText(renderer.wanted>0?stars.toString():"");
                if(renderer.inVehicle!=null) hudSpeed.setText(Math.round(Math.abs(renderer.inVehicle.speed)*3.6)+" km/h");
                hudFps.setText(save.showFps?Math.round(renderer.fps)+" FPS":"");
                updateControlVisibility();
                minimap.invalidate();
            }
            ui.postDelayed(this,33);
        }
    };

    // ---------- GTA homepage ----------
    private void buildHome(){
        homeScreen=new FrameLayout(this);
        GradientDrawable bg=new GradientDrawable(GradientDrawable.Orientation.TOP_BOTTOM,
            new int[]{Color.rgb(38,52,92),Color.rgb(120,70,90),Color.rgb(230,140,80),Color.rgb(30,32,44)});
        homeScreen.setBackground(bg);
        // skyline silhouette (simple bars)
        LinearLayout sky=new LinearLayout(this); sky.setOrientation(LinearLayout.HORIZONTAL); sky.setGravity(Gravity.BOTTOM);
        int[] hs={120,190,90,240,150,280,110,200,160,260,100,180,220,130,170,240};
        for(int h:hs){ View v=new View(this); v.setBackgroundColor(Color.argb(160,18,20,30));
            LinearLayout.LayoutParams p=new LinearLayout.LayoutParams(0,h,1); p.setMargins(2,0,2,0); sky.addView(v,p); }
        homeScreen.addView(sky,lp(-1,300,Gravity.BOTTOM,0,0,0,0));
        TextView title=mkText("撤离行动",44,Color.rgb(255,233,168)); title.setShadowLayer(12,0,3,Color.BLACK);
        homeScreen.addView(title,lp(-2,-2,Gravity.TOP|Gravity.LEFT,36,26,0,0));
        TextView sub=mkText("自由之城 · OPEN WORLD",15,Color.WHITE); sub.setShadowLayer(8,0,2,Color.BLACK);
        homeScreen.addView(sub,lp(-2,-2,Gravity.TOP|Gravity.LEFT,40,92,0,0));
        homeStats=mkText("",14,Color.WHITE); homeStats.setBackground(glass(70,120)); homeStats.setPadding(18,12,18,12);
        homeScreen.addView(homeStats,lp(420,-2,Gravity.TOP|Gravity.RIGHT,0,26,24,0));
        LinearLayout menu=new LinearLayout(this); menu.setOrientation(LinearLayout.VERTICAL);
        String[][] items={{"▶ 开始游戏","start"},{"仓库","warehouse"},{"联络人","contacts"},{"任务","tasks"},{"市场","market"},{"改枪 / 配装","modding"},{"设置","settings"},{"检查更新","update"}};
        for(final String[] it:items){
            Button b=mkBtn(it[0],18); b.setGravity(Gravity.LEFT|Gravity.CENTER_VERTICAL); b.setPadding(22,0,0,0);
            LinearLayout.LayoutParams p=new LinearLayout.LayoutParams(300,58); p.setMargins(0,5,0,5); menu.addView(b,p);
            b.setOnClickListener(new View.OnClickListener(){ public void onClick(View v){ onHomeMenu(it[1]); } });
        }
        homeScreen.addView(menu,lp(320,-2,Gravity.LEFT|Gravity.CENTER_VERTICAL,32,0,0,0));
        TextView ver=mkText("v"+VERSION+" 原生引擎版 · JER-AN20 全面屏 · 存档保留（原生版首次需在设置里导入旧网页存档）",12,Color.WHITE);
        homeScreen.addView(ver,lp(-2,-2,Gravity.BOTTOM|Gravity.LEFT,36,0,0,16));
        root.addView(homeScreen,new FrameLayout.LayoutParams(-1,-1));
    }
    private void refreshHome(){
        homeStats.setText("科恩币 ¥"+save.currency+"\n仓库 "+save.warehouseCells()+"/64 格 · 价值 ¥"+save.warehouseValue()
            +"\n任务完成 "+save.completedMissions.size()+" · 车辆 "+save.ownedVehicles.size()+" 辆\n击杀 "+save.statKills+" · 最佳单局 ¥"+save.statBestHaul);
    }
    private void onHomeMenu(String k){
        if(k.equals("start")) enterWorld();
        else if(k.equals("warehouse")) showWarehouse();
        else if(k.equals("contacts")) showContacts();
        else if(k.equals("tasks")) showTasks();
        else if(k.equals("market")) showMarket();
        else if(k.equals("modding")) showModding();
        else if(k.equals("settings")) showSettings();
        else if(k.equals("update")) checkUpdate(true);
    }
    private void showHome(){
        inGame=false; renderer.inWorld=false; renderer.paused=true;
        hud.setVisibility(View.GONE); homeScreen.setVisibility(View.VISIBLE);
        subScreen.setVisibility(View.GONE); loadingScreen.setVisibility(View.GONE);
        bagScreen.setVisibility(View.GONE); pauseScreen.setVisibility(View.GONE); layoutScreen.setVisibility(View.GONE);
        refreshHome();
    }
    private void enterWorld(){
        homeScreen.setVisibility(View.GONE); subScreen.setVisibility(View.GONE);
        loadingScreen.setVisibility(View.VISIBLE);
        final String[] tips={"提示：每扇门都能打开，按开门键进屋搜刮。","提示：按上车键开车，油门/刹车/方向键驾驶。","提示：撞到行人会增加通缉星，去联络人处交罚款清除。","提示：任务标记是黄色光柱，小地图上也有黄点。","提示：死了会在诊所复活，仓库不会丢。"};
        loadTip.setText(tips[(int)(Math.random()*tips.length)]);
        final int[] prog={0};
        final Runnable step=new Runnable(){ public void run(){
            prog[0]+=20; loadBar.setProgress(prog[0]);
            if(prog[0]<100) ui.postDelayed(this,160);
            else {
                loadingScreen.setVisibility(View.GONE);
                renderer.resetPlayerToSave();
                renderer.inWorld=true; renderer.paused=false; inGame=true;
                hud.setVisibility(View.VISIBLE); applyLayout();
                toast("欢迎来到自由之城：自由漫游，接任务赚钱，买车买枪");
            }
        }};
        loadBar.setProgress(0); ui.postDelayed(step,160);
    }
    private void buildLoading(){
        loadingScreen=new FrameLayout(this);
        loadingScreen.setBackgroundColor(Color.rgb(14,16,24));
        TextView t=mkText("自由之城",34,Color.rgb(255,233,168)); loadingScreen.addView(t,lp(-2,-2,Gravity.CENTER,0,-60,0,0));
        loadBar=new ProgressBar(this,null,android.R.attr.progressBarStyleHorizontal); loadBar.setMax(100);
        loadingScreen.addView(loadBar,lp(600,24,Gravity.CENTER,0,0,0,0));
        loadTip=mkText("",14,Color.WHITE); loadingScreen.addView(loadTip,lp(-2,-2,Gravity.CENTER,0,50,0,0));
        loadingScreen.setVisibility(View.GONE);
        root.addView(loadingScreen,new FrameLayout.LayoutParams(-1,-1));
    }
    private void depositBag(){
        if(renderer==null||renderer.bag.isEmpty()) return;
        for(SaveManager.Item it:renderer.bag){ if(save.warehouseCells()+it.gw*it.gh<=64) save.warehouse.add(it.copy()); }
        renderer.bag.clear(); save.save();
    }
    private void pauseGame(){
        if(!inGame) return; renderer.paused=true; pauseScreen.setVisibility(View.VISIBLE); renderer.savePosition();
    }
    private void buildPause(){
        pauseScreen=new FrameLayout(this); pauseScreen.setBackgroundColor(Color.argb(160,0,0,0));
        LinearLayout col=new LinearLayout(this); col.setOrientation(LinearLayout.VERTICAL); col.setGravity(Gravity.CENTER);
        TextView t=mkText("已暂停",28,Color.WHITE); col.addView(t);
        Button cont=mkBtn("继续游戏",17); cont.setOnClickListener(new View.OnClickListener(){ public void onClick(View v){ pauseScreen.setVisibility(View.GONE); renderer.paused=false; } });
        Button home=mkBtn("保存并回主页",17); home.setOnClickListener(new View.OnClickListener(){ public void onClick(View v){ renderer.savePosition(); depositBag(); pauseScreen.setVisibility(View.GONE); showHome(); } });
        LinearLayout.LayoutParams p=new LinearLayout.LayoutParams(320,60); p.setMargins(0,8,0,8);
        col.addView(cont,p); col.addView(home,p);
        pauseScreen.addView(col,lp(-2,-2,Gravity.CENTER,0,0,0,0));
        pauseScreen.setVisibility(View.GONE);
        root.addView(pauseScreen,new FrameLayout.LayoutParams(-1,-1));
    }

    // ---------- sub screens (warehouse/contacts/tasks/market/modding/settings) ----------
    private void buildSub(){
        subScreen=new FrameLayout(this);
        GradientDrawable bg=new GradientDrawable(GradientDrawable.Orientation.TOP_BOTTOM,new int[]{Color.rgb(22,28,38),Color.rgb(12,14,20)});
        subScreen.setBackground(bg);
        subTitle=mkText("",24,Color.rgb(255,233,168));
        subScreen.addView(subTitle,lp(-2,-2,Gravity.TOP|Gravity.LEFT,28,18,0,0));
        Button back=mkBtn("返回主页",15);
        back.setOnClickListener(new View.OnClickListener(){ public void onClick(View v){ showHome(); } });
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
        // background cells
        for(int r=0;r<rows;r++) for(int c=0;c<cols;c++){
            View cell=new View(this); GradientDrawable d=new GradientDrawable(); d.setColor(Color.argb(40,255,255,255)); d.setCornerRadius(10);
            d.setStroke(1,Color.argb(60,255,255,255)); cell.setBackground(d);
            GridLayout.LayoutParams p=new GridLayout.LayoutParams(GridLayout.spec(r),GridLayout.spec(c));
            p.width=86; p.height=86; p.setMargins(3,3,3,3); gl.addView(cell,p);
        }
        // place items first-fit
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
            TextView tv=new TextView(this);
            tv.setText(it.icon+"\n"+it.name+"\n¥"+it.value); tv.setTextSize(10); tv.setTextColor(Color.WHITE); tv.setGravity(Gravity.CENTER);
            GradientDrawable d=new GradientDrawable(); d.setColor(Color.argb(70,255,255,255)); d.setCornerRadius(12);
            d.setStroke(3,colors[Math.max(0,Math.min(4,it.rarity))]); tv.setBackground(d);
            GridLayout.LayoutParams p=new GridLayout.LayoutParams(GridLayout.spec(fy,gh),GridLayout.spec(fx,gw));
            p.width=86*gw+6*(gw-1); p.height=86*gh+6*(gh-1); p.setMargins(3,3,3,3);
            tv.setOnClickListener(new View.OnClickListener(){ public void onClick(View v){
                if(warehouse) showItemDialog(it,fi,true); else showItemDialog(it,fi,false);
            }});
            gl.addView(tv,p);
        }
        return gl;
    }
    private void showItemDialog(final SaveManager.Item it,final int idx,final boolean warehouse){
        String[] rar={"普通","优秀","稀有","史诗","传说"};
        AlertDialog.Builder b=new AlertDialog.Builder(this);
        b.setTitle(it.icon+" "+it.name+"（"+rar[Math.max(0,Math.min(4,it.rarity))]+"）");
        b.setMessage("价值 ¥"+it.value+" · 出售得 ¥"+Math.round(it.value*save.fluct)+"\n重量 "+it.w+"kg · 占格 "+it.gw+"×"+it.gh);
        if(warehouse){
            b.setPositiveButton("出售",new android.content.DialogInterface.OnClickListener(){ public void onClick(android.content.DialogInterface d,int w){
                save.warehouse.remove(idx); save.currency+=Math.round(it.value*save.fluct); save.save(); showWarehouse(); } });
            b.setNeutralButton("丢弃",new android.content.DialogInterface.OnClickListener(){ public void onClick(android.content.DialogInterface d,int w){
                save.warehouse.remove(idx); save.save(); showWarehouse(); } });
        } else {
            b.setPositiveButton("丢弃",new android.content.DialogInterface.OnClickListener(){ public void onClick(android.content.DialogInterface d,int w){
                renderer.bag.remove(idx); showBag(); } });
        }
        b.setNegativeButton("关闭",null); b.show();
    }
    private void showWarehouse(){
        openSub("仓库");
        subBody.addView(rowText("科恩币 ¥"+save.currency+" · 总价值 ¥"+Math.round(save.warehouseValue()*save.fluct)+" · 容量 "+save.warehouseCells()+"/64 格 · 行情 ×"+String.format("%.2f",save.fluct)));
        LinearLayout btns=new LinearLayout(this);
        Button s1=rowBtn("按价值排序"); s1.setOnClickListener(new View.OnClickListener(){ public void onClick(View v){
            java.util.Collections.sort(save.warehouse,new java.util.Comparator<SaveManager.Item>(){ public int compare(SaveManager.Item a,SaveManager.Item b){ return b.value-a.value; } });
            save.save(); showWarehouse(); } });
        Button s2=rowBtn("卖白色杂物"); s2.setOnClickListener(new View.OnClickListener(){ public void onClick(View v){
            long s=0; java.util.Iterator<SaveManager.Item> it=save.warehouse.iterator();
            while(it.hasNext()){ SaveManager.Item i=it.next(); if(i.rarity==0){ s+=Math.round(i.value*save.fluct); it.remove(); } }
            save.currency+=s; save.save(); showWarehouse(); } });
        Button s3=rowBtn("全部出售"); s3.setOnClickListener(new View.OnClickListener(){ public void onClick(View v){
            long s=0; for(SaveManager.Item i:save.warehouse) s+=Math.round(i.value*save.fluct);
            save.currency+=s; save.warehouse.clear(); save.save(); showWarehouse(); } });
        btns.addView(s1); btns.addView(s2); btns.addView(s3); subBody.addView(btns);
        subBody.addView(buildGrid(save.warehouse,8,8,true));
        subBody.addView(rowText("点物品查看详情/出售。白色普通 · 绿色优秀 · 蓝色稀有 · 紫色史诗 · 金色传说"));
    }
    private void showContacts(){
        openSub("联络人");
        subBody.addView(rowText("军火商 · 迪克文森（武器 9 折）"));
        for(final String wid:new String[]{"akm","mp5","s12k"}){
            LinearLayout row=new LinearLayout(this);
            row.addView(rowText(GameRenderer.weaponName(wid)+" ¥"+Math.round(GameRenderer.weaponPrice(wid)*0.9)));
            Button b=rowBtn(save.ownedWeapons.contains(wid)?"已拥有":"购买");
            b.setEnabled(!save.ownedWeapons.contains(wid));
            b.setOnClickListener(new View.OnClickListener(){ public void onClick(View v){ buyWeapon(wid,0.9); showContacts(); } });
            row.addView(b); subBody.addView(row);
        }
        subBody.addView(rowText("医生 · 艾薇塔（药品 8 折）"));
        String[][] meds={{"bandage","绷带 止血","400"},{"painkiller","止痛药","600"},{"surgery","手术包 治骨折","1800"},{"medkit","医疗包 回50","1200"}};
        for(final String[] m:meds){
            LinearLayout row=new LinearLayout(this);
            row.addView(rowText(m[1]+" ¥"+Math.round(Integer.parseInt(m[2])*0.8)+" · 已存 "+save.meds.getOrDefault(m[0],0)));
            Button b=rowBtn("购买"); b.setOnClickListener(new View.OnClickListener(){ public void onClick(View v){ buyMed(m[0],0.8); showContacts(); } });
            row.addView(b); subBody.addView(row);
        }
        subBody.addView(rowText("修车铺 · 老周（买车 / 清通缉）"));
        String[][] cars={{"sedan","轿车","15000"},{"pickup","皮卡","22000"},{"taxi","出租车","18000"},{"suv","SUV","26000"}};
        for(final String[] c:cars){
            LinearLayout row=new LinearLayout(this);
            row.addView(rowText(c[1]+" ¥"+c[2]+(save.ownedVehicles.contains(c[0])?" · 已拥有（车库取车）":"")));
            Button b=rowBtn(save.ownedVehicles.contains(c[0])?"已拥有":"购买");
            b.setEnabled(!save.ownedVehicles.contains(c[0]));
            b.setOnClickListener(new View.OnClickListener(){ public void onClick(View v){
                long price=Long.parseLong(c[2]); if(save.currency<price){ toast("科恩币不足"); return; }
                save.currency-=price; save.ownedVehicles.add(c[0]); save.save(); toast("已买入"+c[1]+"，去车库附近上车"); showContacts(); } });
            row.addView(b); subBody.addView(row);
        }
        LinearLayout row=new LinearLayout(this);
        row.addView(rowText("交罚款清通缉星（当前 ★"+renderer.wanted+"）¥"+(800*Math.max(1,renderer.wanted))));
        Button b=rowBtn("清除通缉"); b.setOnClickListener(new View.OnClickListener(){ public void onClick(View v){
            int fine=800*Math.max(1,renderer.wanted); if(save.currency<fine){ toast("科恩币不足"); return; }
            save.currency-=fine; renderer.wanted=0; save.save(); toast("通缉已清除"); showContacts(); } });
        row.addView(b); subBody.addView(row);
    }
    private void buyWeapon(String wid,double disc){
        long p=Math.round(GameRenderer.weaponPrice(wid)*disc);
        if(save.currency<p){ toast("科恩币不足"); return; }
        save.currency-=p; save.ownedWeapons.add(wid); save.save(); toast("已购买 "+GameRenderer.weaponName(wid));
    }
    private void buyMed(String k,double disc){
        int base=k.equals("bandage")?400:k.equals("painkiller")?600:k.equals("surgery")?1800:1200;
        long p=Math.round(base*disc);
        if(save.currency<p){ toast("科恩币不足"); return; }
        save.currency-=p; save.meds.put(k,save.meds.getOrDefault(k,0)+1); save.save();
    }
    private void showTasks(){
        openSub("任务");
        subBody.addView(rowText("主线任务（黄色光柱标记，小地图黄点）"));
        for(final GameRenderer.Mission m:renderer.missions){
            boolean done=save.completedMissions.contains(m.id);
            boolean active=renderer.activeMission!=null&&renderer.activeMission.id.equals(m.id);
            LinearLayout row=new LinearLayout(this);
            row.addView(rowText(m.name+"\n"+m.desc+" · "+m.giver+" · 奖励 ¥"+m.reward+(done?" · ✅已完成":active?" · ▶进行中":"")));
            Button b=rowBtn(done?"已完成":active?"进行中":"接取");
            b.setEnabled(!done&&!active);
            b.setOnClickListener(new View.OnClickListener(){ public void onClick(View v){ renderer.startMission(m.id); showTasks(); toast("任务已接取，开始游戏后前往黄色标记"); } });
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
        for(final String[] w:GameRenderer.WEAPON_DEFS){
            LinearLayout row=new LinearLayout(this);
            row.addView(rowText(w[1]+" ¥"+w[5]));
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
    private void showSettings(){
        openSub("设置");
        subBody.addView(rowText("视角灵敏度"));
        SeekBar sens=new SeekBar(this); sens.setMax(25); sens.setProgress((int)((save.sens-0.5f)*10));
        subBody.addView(sens);
        subBody.addView(rowText("音量"));
        SeekBar vol=new SeekBar(this); vol.setMax(10); vol.setProgress((int)(save.vol*10));
        subBody.addView(vol);
        subBody.addView(rowText("画质（麒麟985 建议均衡）"));
        LinearLayout qrow=new LinearLayout(this);
        for(final String[] q:new String[][]{{"smooth","流畅"},{"balanced","均衡"},{"hd","高清"}}){
            Button b=rowBtn(q[1]+(save.quality.equals(q[0])?" ✓":""));
            b.setOnClickListener(new View.OnClickListener(){ public void onClick(View v){ save.quality=q[0]; renderer.quality=q[0]; save.save(); showSettings(); } });
            qrow.addView(b);
        }
        subBody.addView(qrow);
        final CheckBox fpsCb=new CheckBox(this); fpsCb.setText("显示 FPS"); fpsCb.setTextColor(Color.WHITE); fpsCb.setChecked(save.showFps); subBody.addView(fpsCb);
        final CheckBox invYCb=new CheckBox(this); invYCb.setText("反转视角Y轴"); invYCb.setTextColor(Color.WHITE); invYCb.setChecked(save.invertY); subBody.addView(invYCb);
        final CheckBox invMCb=new CheckBox(this); invMCb.setText("移动方向反转（默认关）"); invMCb.setTextColor(Color.WHITE); invMCb.setChecked(save.invertMove); subBody.addView(invMCb);
        subBody.addView(rowText("更新服务器地址（version.json）"));
        final EditText urlEt=new EditText(this); urlEt.setText(save.updateUrl); urlEt.setTextColor(Color.WHITE); subBody.addView(urlEt);
        Button saveBtn=rowBtn("保存设置");
        saveBtn.setOnClickListener(new View.OnClickListener(){ public void onClick(View v){
            save.sens=0.5f+sens.getProgress()/10f; save.vol=vol.getProgress()/10f;
            save.showFps=fpsCb.isChecked(); save.invertY=invYCb.isChecked(); save.invertMove=invMCb.isChecked();
            String u=urlEt.getText().toString().trim(); if(u.length()>0) save.updateUrl=u;
            save.save(); toast("设置已保存"); } });
        subBody.addView(saveBtn);
        Button editBtn=rowBtn("🎛 编辑按键布局");
        editBtn.setOnClickListener(new View.OnClickListener(){ public void onClick(View v){ openLayoutEditor(); } });
        subBody.addView(editBtn);
        Button resetBtn=rowBtn("恢复默认布局");
        resetBtn.setOnClickListener(new View.OnClickListener(){ public void onClick(View v){ layoutObj=defaultLayout(); save.buttonLayoutJson=layoutObj.toString(); save.save(); applyLayout(); toast("布局已恢复默认"); } });
        subBody.addView(resetBtn);
        subBody.addView(rowText("存档备份 / 导入旧网页存档\n原生版无法直接读取旧 WebView 存档。在旧版设置里导出存档文本，粘贴到下面导入，科恩币/仓库/武器都会迁移。"));
        final EditText saveEt=new EditText(this); saveEt.setHint("粘贴旧版导出的存档文本"); saveEt.setTextColor(Color.WHITE); saveEt.setMinLines(4);
        subBody.addView(saveEt);
        LinearLayout srow=new LinearLayout(this);
        Button exp=rowBtn("导出存档"); exp.setOnClickListener(new View.OnClickListener(){ public void onClick(View v){ saveEt.setText(save.exportText()); toast("已导出，复制保存好"); } });
        Button imp=rowBtn("导入存档"); imp.setOnClickListener(new View.OnClickListener(){ public void onClick(View v){
            boolean ok=save.importText(saveEt.getText().toString());
            if(ok){ layoutObj=null; applyLayout(); toast("导入成功，账号数据已迁移"); showSettings(); } else toast("导入失败：格式不对"); } });
        srow.addView(exp); srow.addView(imp); subBody.addView(srow);
        subBody.addView(rowText("版本 v"+VERSION+" 原生引擎版 · 适配华为 Nova 7 Pro (JER-AN20)"));
    }

    // ---------- bag ----------
    private void buildBag(){
        bagScreen=new FrameLayout(this); bagScreen.setBackgroundColor(Color.argb(170,0,0,0));
        bagScreen.setVisibility(View.GONE);
        root.addView(bagScreen,new FrameLayout.LayoutParams(-1,-1));
    }
    private void showBag(){
        if(!inGame) return;
        renderer.paused=true;
        bagScreen.removeAllViews();
        LinearLayout col=new LinearLayout(this); col.setOrientation(LinearLayout.VERTICAL); col.setPadding(24,18,24,18);
        col.setBackground(glass(80,120));
        TextView t=mkText("背包（本局）· 总价值 ¥"+renderer.bagValue()+" · "+renderer.bagCells()+"/"+(renderer.bagCols*renderer.bagRows)+" 格",17,Color.WHITE);
        col.addView(t);
        col.addView(buildGrid(renderer.bag,renderer.bagCols,renderer.bagRows,false));
        TextView med=mkText("药品：绷带×"+save.meds.getOrDefault("bandage",0)+" 止痛×"+save.meds.getOrDefault("painkiller",0)+" 手术×"+save.meds.getOrDefault("surgery",0)+" 医疗包×"+save.meds.getOrDefault("medkit",0),13,Color.WHITE);
        col.addView(med);
        Button close=mkBtn("关闭",16);
        close.setOnClickListener(new View.OnClickListener(){ public void onClick(View v){ bagScreen.setVisibility(View.GONE); renderer.paused=false; } });
        col.addView(close);
        bagScreen.addView(col,lp(-2,-2,Gravity.CENTER,0,0,0,0));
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
        String[] keys={"joy","btnFire","btnAds","btnJump","btnDoor","btnCar","btnLoot","btnReload","btnSwap","btnMed","btnBag","btnPause","btnGas","btnBrake","btnLeft","btnRight","btnHand"};
        for(final String k:keys){
            JSONObject v=editLayout.optJSONObject(k); if(v==null) continue;
            Button b=mkBtn(k,11);
            int sz=(int)(70*v.optDouble("scale",1));
            FrameLayout.LayoutParams p=new FrameLayout.LayoutParams(sz,sz); p.gravity=Gravity.TOP|Gravity.LEFT;
            p.leftMargin=(int)(v.optDouble("x",50)/100*W)-sz/2; p.topMargin=(int)(v.optDouble("y",50)/100*H)-sz/2;
            b.setLayoutParams(p); b.setAlpha((float)v.optDouble("opacity",1));
            if(k.equals(editSel)) b.setBackground(glass(140,255));
            b.setOnTouchListener(new View.OnTouchListener(){
                float sx,sy,ox,oy;
                public boolean onTouch(View view,MotionEvent e){
                    if(e.getActionMasked()==MotionEvent.ACTION_DOWN){ editSel=k; editSelName.setText("已选中："+k);
                        try{ editSize.setProgress((int)((editLayout.getJSONObject(k).optDouble("scale",1)-0.7)*100));
                             editOpacity.setProgress((int)((editLayout.getJSONObject(k).optDouble("opacity",1)-0.3)*100)); }catch(Exception ignored){}
                        sx=e.getRawX(); sy=e.getRawY();
                        try{ ox=(float)editLayout.getJSONObject(k).optDouble("x",50); oy=(float)editLayout.getJSONObject(k).optDouble("y",50); }catch(Exception ignored){}
                        renderEditArea(); return true; }
                    if(e.getActionMasked()==MotionEvent.ACTION_MOVE){
                        try{ JSONObject vv=editLayout.getJSONObject(k);
                            vv.put("x",Math.max(3,Math.min(97,ox+(e.getRawX()-sx)/getResources().getDisplayMetrics().widthPixels*100)));
                            vv.put("y",Math.max(4,Math.min(96,oy+(e.getRawY()-sy)/getResources().getDisplayMetrics().heightPixels*100))); }catch(Exception ignored){}
                        renderEditArea(); return true; }
                    return true;
                }
            });
            editArea.addView(b);
        }
    }

    // ---------- auto update (native) ----------
    private void checkUpdate(final boolean manual){
        new Thread(new Runnable(){ public void run(){
            String txt=null;
            try{
                HttpURLConnection c=(HttpURLConnection)new URL(save.updateUrl).openConnection();
                c.setConnectTimeout(6000); c.setReadTimeout(6000); c.setUseCaches(false);
                BufferedReader br=new BufferedReader(new InputStreamReader(c.getInputStream(),"UTF-8"));
                StringBuilder sb=new StringBuilder(); String line; while((line=br.readLine())!=null) sb.append(line);
                br.close(); txt=sb.toString();
            }catch(Exception ignored){}
            if(txt==null){ if(manual) ui.post(new Runnable(){ public void run(){ toast("检查更新失败：连不上更新服务器"); } }); return; }
            try{
                JSONObject m=new JSONObject(txt);
                int code=m.optInt("versionCode",0); String ver=m.optString("version","0");
                if(code>VERSION_CODE){
                    final String apk=m.optString("apkUrl",""); final String log=m.optString("changelog","");
                    ui.post(new Runnable(){ public void run(){
                        AlertDialog.Builder b=new AlertDialog.Builder(MainActivity.this);
                        b.setTitle("发现新版本 v"+ver);
                        b.setMessage(log+"\n\n下载安装即可覆盖升级，存档自动保留。");
                        b.setPositiveButton("下载新版APK",new android.content.DialogInterface.OnClickListener(){
                            public void onClick(android.content.DialogInterface d,int w){
                                try{ startActivity(new Intent(Intent.ACTION_VIEW,Uri.parse(apk))); }catch(Exception ignored){} } });
                        b.setNegativeButton("以后再说",null); b.show();
                    }});
                } else if(manual) ui.post(new Runnable(){ public void run(){ toast("已是最新版本 v"+VERSION); } });
            }catch(Exception ignored){ if(manual) ui.post(new Runnable(){ public void run(){ toast("更新数据格式不对"); } }); }
        }}).start();
    }
}
