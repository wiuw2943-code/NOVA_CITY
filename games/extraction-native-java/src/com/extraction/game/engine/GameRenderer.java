package com.extraction.game.engine;

import android.opengl.GLES20;
import android.opengl.GLSurfaceView;
import android.opengl.Matrix;
import com.extraction.game.SaveManager;
import javax.microedition.khronos.egl.EGLConfig;
import javax.microedition.khronos.opengles.GL10;
import java.nio.ByteBuffer;
import java.nio.ByteOrder;
import java.nio.FloatBuffer;
import java.util.Random;

/** Custom OpenGL ES 2.0 engine renderer: own shaders, mesh drawing, FPS + chase camera,
 *  player/vehicle/pedestrian updates, doors, shooting, missions, wanted/police. */
public class GameRenderer implements GLSurfaceView.Renderer {
    public interface Listener { void onMessage(String msg); void onMissionComplete(String id,int reward); void onPlayerDown(); }
    public Listener listener;
    public final World world=new World();
    public SaveManager save;

    // input (set from UI thread)
    public volatile float joyX=0, joyY=0; // joyY<0 = forward (push up)
    public volatile boolean firing=false, ads=false, sprintKey=false, jumpKey=false;
    public volatile boolean gas=false, brake=false, steerL=false, steerR=false, handbrake=false;
    public volatile boolean keyFwd=false,keyBack=false,keyLeft=false,keyRight=false;
    public volatile float lookDX=0, lookDY=0;
    public volatile boolean inWorld=false, paused=true;

    // player state
    public float px=-82,pz=82,py=1.7f,yaw=2.35f,pitch=0,vy=0; public boolean onGround=true,crouch=false;
    public float hp=100,stam=100; public boolean bleed=false,fracture=false; public float pain=0;
    public int armorLv=2; public float armorDur=80;
    public String[] slots={"m4a1","pistol","knife"}; public int slot=0;
    public int[] mag={30,12,999}, reserve={120,120,0};
    public float reloadT=0, fireCd=0, walkT=0;
    public java.util.List<SaveManager.Item> bag=new java.util.ArrayList<>();
    public int bagCols=6,bagRows=4;
    public int kills=0;
    public World.Vehicle inVehicle=null;
    public float camX,camY,camZ;
    public String promptText="";
    public float fps=60;
    // missions
    public static class Mission { public String id,name,desc,giver; public int reward; public float tx,tz; public String type; public float tx2,tz2; public int need; }
    public final java.util.List<Mission> missions=new java.util.ArrayList<>();
    public Mission activeMission=null; public int missionStage=0; public float missionTimer=0; public int missionCount=0;
    public float markerX=0,markerZ=0; public boolean markerOn=false;
    public int wanted=0; public float bustedT=0;
    private World.Vehicle policeCar=null;
    private float policeSpawnT=0;

    private int program, aPos,aNorm,aUV, uMVP,uModel,uTex,uTint,uUvScale,uFogColor,uFogNear,uFogFar,uCamPos,uSunDir,uAlpha;
    private Mesh cube,plane,cyl,cone,sphere;
    private final TextureGen textures=new TextureGen();
    private final float[] proj=new float[16], view=new float[16], vp=new float[16], model=new float[16], tmpM=new float[16];
    private long lastNs=0; private final Random rnd=new Random(7);
    private float time=0;
    public String quality="balanced";
    private int width=1,height=1;
    private float gunKick=0;

    public static final String[][] WEAPON_DEFS={
        {"akm","AKM 突击步枪","38","0.11","30","12000"},{"m4a1","M4A1 突击步枪","30","0.09","30","14000"},
        {"mp5","MP5 冲锋枪","22","0.06","32","8000"},{"s12k","S12K 霰弹枪","11","0.7","6","9000"},
        {"mosin","莫辛 栓动狙击枪","95","1.4","5","16000"},{"pistol","手枪","20","0.25","12","2500"},{"knife","军刀","55","0.45","999","800"}};
    public static String weaponName(String id){ for(String[] w:WEAPON_DEFS) if(w[0].equals(id)) return w[1]; return id; }
    public static int weaponPrice(String id){ for(String[] w:WEAPON_DEFS) if(w[0].equals(id)) return Integer.parseInt(w[5]); return 0; }
    private float wDmg(String id){ for(String[] w:WEAPON_DEFS) if(w[0].equals(id)) return Float.parseFloat(w[2]); return 20; }
    private float wRate(String id){ for(String[] w:WEAPON_DEFS) if(w[0].equals(id)) return Float.parseFloat(w[3]); return 0.2f; }
    private int wMag(String id){ for(String[] w:WEAPON_DEFS) if(w[0].equals(id)) return Integer.parseInt(w[4]); return 30; }

    public GameRenderer(){
        world.build();
        addMission("m1","送货到商店","把仓库的包裹送到商店（黄色标记）","联络人·迪克文森",3000,"deliver",0,-38,24,-24,0);
        addMission("m2","接送乘客","开车到标记处接乘客，再送到诊所","联络人·艾薇塔",4500,"taxi",30,30,-22,-34,0);
        addMission("m3","收集物资","在建筑里搜刮任意 3 件物资","联络人·迪克文森",4000,"collect",0,0,0,0,3);
        addMission("m4","限时到达车库","90 秒内到达车库标记","联络人·修车铺老周",5000,"timed",30,34,0,0,0);
        addMission("m5","送货到警局","把文件送到警局小站","联络人·艾薇塔",3500,"deliver",24,-24,-34,30,0);
    }
    private void addMission(String id,String n,String d,String g,int r,String t,float x,float z,float x2,float z2,int need){
        Mission m=new Mission(); m.id=id;m.name=n;m.desc=d;m.giver=g;m.reward=r;m.type=t;m.tx=x;m.tz=z;m.tx2=x2;m.tz2=z2;m.need=need; missions.add(m);
    }
    public void startMission(String id){
        for(Mission m:missions) if(m.id.equals(id)){ activeMission=m; missionStage=0; missionCount=0;
            missionTimer="timed".equals(m.type)?90:0; markerX=m.tx; markerZ=m.tz; markerOn=true;
            if(save!=null){ save.activeMission=id; save.save(); }
            msg("任务开始："+m.name+"\n"+m.desc); return; }
    }
    private void completeMission(){
        if(activeMission==null) return;
        int r=activeMission.reward;
        if(save!=null){ save.currency+=r; if(!save.completedMissions.contains(activeMission.id)) save.completedMissions.add(activeMission.id);
            save.statMissions++; save.activeMission=""; save.save(); }
        msg("✅ 任务完成："+activeMission.name+"\n奖励 ¥"+r);
        if(listener!=null) listener.onMissionComplete(activeMission.id,r);
        activeMission=null; markerOn=false;
    }
    private void msg(String s){ if(listener!=null) listener.onMessage(s); }

    public void resetPlayerToSave(){
        if(save!=null&&save.hasPos){ px=(float)save.playerX; pz=(float)save.playerZ; }
        hp=100; stam=100; bleed=false; fracture=false; pain=0; inVehicle=null;
        String pre=save!=null?save.loadout:"assault";
        if("sniper".equals(pre)){ slots[0]="mosin"; armorLv=1; bagRows=3; }
        else if("scav".equals(pre)){ slots[0]="knife"; armorLv=0; bagRows=6; }
        else { slots[0]="m4a1"; armorLv=2; bagRows=4; }
        slots[1]="pistol"; slots[2]="knife"; slot=0;
        for(int i=0;i<3;i++){ mag[i]=wMag(slots[i]); reserve[i]="knife".equals(slots[i])?0:120; }
        armorDur=armorLv==1?50:armorLv==2?80:armorLv==3?120:0;
        bag.clear();
        if(save!=null) wanted=save.wanted;
        if(save!=null&&save.activeMission!=null&&save.activeMission.length()>0) startMission(save.activeMission);
    }
    public void respawnAtClinic(){
        px=world.clinicX+4; pz=world.clinicZ+6; hp=100; bleed=false; fracture=false; pain=0; inVehicle=null;
        if(save!=null){ save.currency=Math.max(0,save.currency-500); save.save(); }
        msg("你在诊所醒来，医疗费 -¥500。仓库和装备都在。");
    }

    @Override public void onSurfaceCreated(GL10 gl,EGLConfig cfg){
        GLES20.glClearColor(0.62f,0.72f,0.84f,1f);
        GLES20.glEnable(GLES20.GL_DEPTH_TEST);
        GLES20.glEnable(GLES20.GL_CULL_FACE); GLES20.glCullFace(GLES20.GL_BACK);
        program=buildProgram(VS,FS);
        aPos=GLES20.glGetAttribLocation(program,"aPos"); aNorm=GLES20.glGetAttribLocation(program,"aNorm"); aUV=GLES20.glGetAttribLocation(program,"aUV");
        uMVP=GLES20.glGetUniformLocation(program,"uMVP"); uModel=GLES20.glGetUniformLocation(program,"uModel");
        uTex=GLES20.glGetUniformLocation(program,"uTex"); uTint=GLES20.glGetUniformLocation(program,"uTint");
        uUvScale=GLES20.glGetUniformLocation(program,"uUvScale"); uFogColor=GLES20.glGetUniformLocation(program,"uFogColor");
        uFogNear=GLES20.glGetUniformLocation(program,"uFogNear"); uFogFar=GLES20.glGetUniformLocation(program,"uFogFar");
        uCamPos=GLES20.glGetUniformLocation(program,"uCamPos"); uSunDir=GLES20.glGetUniformLocation(program,"uSunDir");
        uAlpha=GLES20.glGetUniformLocation(program,"uAlpha");
        cube=Mesh.cube(); plane=Mesh.plane(); cyl=Mesh.cylinder(12); cone=Mesh.cone(10); sphere=Mesh.sphere(10,7);
        textures.uploadAll();
        lastNs=System.nanoTime();
    }
    @Override public void onSurfaceChanged(GL10 gl,int w,int h){
        width=w; height=h; GLES20.glViewport(0,0,w,h);
        Matrix.perspectiveM(proj,0,70f,(float)w/Math.max(1,h),0.1f,400f);
    }
    private int buildProgram(String vs,String fs){
        int v=compile(GLES20.GL_VERTEX_SHADER,vs), f=compile(GLES20.GL_FRAGMENT_SHADER,fs);
        int p=GLES20.glCreateProgram(); GLES20.glAttachShader(p,v); GLES20.glAttachShader(p,f); GLES20.glLinkProgram(p); return p;
    }
    private int compile(int type,String src){
        int s=GLES20.glCreateShader(type); GLES20.glShaderSource(s,src); GLES20.glCompileShader(s); return s;
    }
    private static final String VS=
        "attribute vec3 aPos; attribute vec3 aNorm; attribute vec2 aUV;\n"+
        "uniform mat4 uMVP; uniform mat4 uModel; uniform float uUvScale;\n"+
        "varying vec2 vUV; varying vec3 vNorm; varying vec3 vWorld;\n"+
        "void main(){ vUV=aUV*uUvScale; vNorm=normalize(mat3(uModel)*aNorm); vec4 wp=uModel*vec4(aPos,1.0); vWorld=wp.xyz; gl_Position=uMVP*vec4(aPos,1.0); }";
    private static final String FS=
        "precision mediump float;\n"+
        "uniform sampler2D uTex; uniform vec3 uTint; uniform vec3 uFogColor; uniform float uFogNear; uniform float uFogFar;\n"+
        "uniform vec3 uCamPos; uniform vec3 uSunDir; uniform float uAlpha;\n"+
        "varying vec2 vUV; varying vec3 vNorm; varying vec3 vWorld;\n"+
        "void main(){ vec4 tex=texture2D(uTex,vUV); vec3 n=normalize(vNorm);\n"+
        " float diff=max(dot(n,normalize(uSunDir)),0.0); float light=0.42+0.62*diff;\n"+
        " vec3 col=tex.rgb*uTint*light;\n"+
        " float d=distance(uCamPos,vWorld); float f=clamp((d-uFogNear)/(uFogFar-uFogNear),0.0,1.0);\n"+
        " col=mix(col,uFogColor,f*f); gl_FragColor=vec4(col,uAlpha); }";

    @Override public void onDrawFrame(GL10 gl){
        long now=System.nanoTime(); float dt=Math.min(0.05f,(now-lastNs)/1e9f); lastNs=now;
        if(dt>0) fps=fps*0.92f+(1f/dt)*0.08f;
        time+=dt;
        if(inWorld&&!paused) update(dt);
        GLES20.glClear(GLES20.GL_COLOR_BUFFER_BIT|GLES20.GL_DEPTH_BUFFER_BIT);
        // camera
        if(inVehicle!=null){
            float back=9f, up=4.2f;
            float cx=inVehicle.x-(float)Math.sin(inVehicle.yaw)*back, cz=inVehicle.z+(float)Math.cos(inVehicle.yaw)*back;
            // vehicle forward is (-sin yaw, -cos yaw)?? define: forward = (sin yaw, cos yaw) in XZ for cars; keep consistent below
            cx=inVehicle.x-(float)Math.sin(inVehicle.yaw)*back; cz=inVehicle.z-(float)Math.cos(inVehicle.yaw)*back;
            camX+=(cx-camX)*Math.min(1,dt*6+0.2f); camY+=(up-camY)*Math.min(1,dt*6+0.2f); camZ+=(cz-camZ)*Math.min(1,dt*6+0.2f);
            Matrix.setLookAtM(view,0,camX,camY,camZ, inVehicle.x,1.2f,inVehicle.z, 0,1,0);
        } else if(inWorld){
            camX=px; camY=py; camZ=pz;
            float lx=px-(float)Math.sin(yaw)*(float)Math.cos(pitch), ly=py+(float)Math.sin(pitch), lz=pz-(float)Math.cos(yaw)*(float)Math.cos(pitch);
            Matrix.setLookAtM(view,0,camX,camY,camZ,lx,ly,lz,0,1,0);
        } else {
            float t=time*0.05f; camX=(float)Math.sin(t)*55; camY=22; camZ=(float)Math.cos(t)*55;
            Matrix.setLookAtM(view,0,camX,camY,camZ,0,2,0,0,1,0);
        }
        Matrix.multiplyMM(vp,0,proj,0,view,0);
        GLES20.glUseProgram(program);
        GLES20.glUniform3f(uSunDir,0.5f,0.85f,0.35f);
        GLES20.glUniform3f(uFogColor,0.62f,0.72f,0.84f);
        float fogFar="smooth".equals(quality)?110f:"hd".equals(quality)?220f:160f;
        GLES20.glUniform1f(uFogNear,28f); GLES20.glUniform1f(uFogFar,fogFar);
        GLES20.glUniform3f(uCamPos,camX,camY,camZ);
        GLES20.glUniform1f(uAlpha,1f);
        // ground
        drawMesh(plane,0,0,0,220,1,220,0,0,TextureGen.GRASS,1,1,1,55f);
        // world boxes
        for(World.Box b:world.boxes){
            Mesh m=b.mesh==1?cyl:b.mesh==2?cone:b.mesh==3?sphere:cube;
            drawMesh(m,b.x,b.y,b.z,b.sx,b.sy,b.sz,b.rotY,b.rotX,b.tex,b.r,b.g,b.b,b.uvScale);
        }
        // doors
        for(World.Door d:world.doors){
            float hx=d.hingeX, hz=d.hingeZ;
            // door panel: pivot at hinge, extends +X in local, rotated by yawClosed+angle
            float ang=d.yawClosed+d.angle;
            float cx=hx+(float)Math.cos(ang)*d.w/2, cz=hz-(float)Math.sin(ang)*d.w/2;
            drawMesh(cube,cx,d.h/2,cz,d.w,d.h,0.08f,ang,0,TextureGen.WOOD,0.75f,0.6f,0.45f,1f);
            // handle
            float hx2=hx+(float)Math.cos(ang)*(d.w-0.18f), hz2=hz-(float)Math.sin(ang)*(d.w-0.18f);
            drawMesh(sphere,hx2,1.05f,hz2,0.12f,0.12f,0.12f,0,0,TextureGen.METAL,1.2f,1.05f,0.5f,1f);
        }
        // loot crates
        for(World.Loot l:world.loots){
            if(l.opened) continue;
            drawMesh(cube,l.x,0.3f,l.z,1,0.6f,1,0,0,TextureGen.WOOD,1.05f,0.95f,0.7f,1f);
            drawMesh(cube,l.x,0.65f,l.z,1.04f,0.1f,1.04f,0,0,TextureGen.METAL,1.1f,0.9f,0.4f,1f);
        }
        // vehicles
        for(World.Vehicle v:world.vehicles) drawVehicle(v);
        if(policeCar!=null) drawVehicle(policeCar);
        // peds
        for(World.Ped p:world.peds) drawPed(p);
        // mission marker beam
        if(markerOn&&inWorld){
            GLES20.glEnable(GLES20.GL_BLEND); GLES20.glBlendFunc(GLES20.GL_SRC_ALPHA,GLES20.GL_ONE_MINUS_SRC_ALPHA);
            GLES20.glUniform1f(uAlpha,0.45f);
            drawMesh(cyl,markerX,8,markerZ,2.2f,16,2.2f,0,0,TextureGen.WHITE,1.2f,1.05f,0.25f,1f);
            drawMesh(cyl,markerX,0.2f,markerZ,5,0.35f,5,0,0,TextureGen.WHITE,1.2f,1.05f,0.25f,1f);
            GLES20.glUniform1f(uAlpha,1f); GLES20.glDisable(GLES20.GL_BLEND);
        }
        // gun viewmodel (on foot only)
        if(inWorld&&inVehicle==null){
            GLES20.glClear(GLES20.GL_DEPTH_BUFFER_BIT);
            float bob=(joyX!=0||joyY!=0||keyFwd||keyBack)?(float)Math.sin(walkT)*0.012f:0;
            // draw gun in camera space: build model from camera pos/yaw/pitch
            float gx=px+(float)Math.cos(yaw)*0.26f-(float)Math.sin(yaw)*0.52f;
            float gz=pz-(float)Math.sin(yaw)*0.26f-(float)Math.cos(yaw)*0.52f;
            float gy=py-0.23f+bob+gunKick;
            drawMesh(cube,gx,gy,gz,0.09f,0.13f,0.42f,yaw,0,TextureGen.METAL,0.35f,0.35f,0.38f,1f);
            float bx=px+(float)Math.cos(yaw)*0.26f-(float)Math.sin(yaw)*0.78f;
            float bz=pz-(float)Math.sin(yaw)*0.26f-(float)Math.cos(yaw)*0.78f;
            drawMesh(cyl,bx,gy+0.02f,bz,0.05f,0.05f,0.3f,yaw,(float)Math.PI/2,TextureGen.METAL,0.45f,0.45f,0.48f,1f);
        }
    }
    private void drawVehicle(World.Vehicle v){
        float s=(float)Math.sin(v.yaw), c=(float)Math.cos(v.yaw);
        boolean big="pickup".equals(v.type)||"suv".equals(v.type);
        float len=big?4.8f:4.2f, wid=big?2.0f:1.8f;
        drawMesh(cube,v.x,0.55f,v.z,wid,0.65f,len,v.yaw,0,TextureGen.METAL,v.r,v.g,v.b,1f);
        drawMesh(cube,v.x-s*0.2f,1.15f,v.z-c*0.2f,wid-0.2f,0.6f,len*0.5f,v.yaw,0,TextureGen.GLASS,0.5f,0.6f,0.7f,1f);
        float[][] wo={{-wid/2+0.15f,-len/2+0.7f},{wid/2-0.15f,-len/2+0.7f},{-wid/2+0.15f,len/2-0.7f},{wid/2-0.15f,len/2-0.7f}};
        for(int i=0;i<4;i++){
            float lx=wo[i][0], lz=wo[i][1];
            float wx=v.x+lx*c+lz*s, wz=v.z-lx*s+lz*c;
            drawMesh(cyl,wx,0.34f,wz,0.68f,0.22f,0.68f,v.yaw+(i<2?v.steerVis:0),(float)Math.PI/2,TextureGen.CONCRETE,0.15f,0.15f,0.15f,1f);
        }
        if("taxi".equals(v.type)) drawMesh(cube,v.x,1.55f,v.z,0.8f,0.22f,0.4f,v.yaw,0,TextureGen.WHITE,1.2f,1.05f,0.3f,1f);
        if(v.police){ drawMesh(cube,v.x,1.52f,v.z,1.1f,0.18f,0.5f,v.yaw,0,TextureGen.WHITE,0.4f,0.5f,1.3f,1f);
            float blink=(time*4)%2<1?1.4f:0.4f; drawMesh(cube,v.x,1.66f,v.z,0.5f,0.14f,0.3f,v.yaw,0,TextureGen.WHITE,blink,0.3f,0.3f,1f); }
        // headlights
        float hx=v.x+s*(len/2), hz=v.z+c*(len/2);
        drawMesh(cube,hx,0.6f,hz,wid-0.3f,0.18f,0.08f,v.yaw,0,TextureGen.WHITE,1.25f,1.2f,0.9f,1f);
    }
    private void drawPed(World.Ped p){
        if(!p.alive&&!p.down) return;
        float y=p.down?0.3f:0f; float rotX=p.down?(float)Math.PI/2:0;
        float swing=p.down?0:(float)Math.sin(p.walkPhase)*0.18f;
        drawMesh(cube,p.x,0.95f+y,p.z,0.7f,1.1f,0.4f,p.yaw,rotX,TextureGen.CONCRETE,p.r,p.g,p.b,1f);
        drawMesh(cube,p.x,1.7f+y,p.z,0.38f,0.38f,0.38f,p.yaw,rotX,TextureGen.WHITE,0.92f,0.72f,0.55f,1f);
        if(!p.down){
            drawMesh(cube,p.x+0.17f,0.25f,p.z+swing,0.24f,0.5f,0.3f,p.yaw,0,TextureGen.CONCRETE,0.25f,0.25f,0.28f,1f);
            drawMesh(cube,p.x-0.17f,0.25f,p.z-swing,0.24f,0.5f,0.3f,p.yaw,0,TextureGen.CONCRETE,0.25f,0.25f,0.28f,1f);
        }
        if(p.hostile) drawMesh(cube,p.x+0.3f,1.15f,p.z-0.3f,0.07f,0.1f,0.5f,p.yaw,0,TextureGen.METAL,0.2f,0.2f,0.2f,1f);
    }
    private void drawMesh(Mesh m,float x,float y,float z,float sx,float sy,float sz,float rotY,float rotX,int tex,float r,float g,float b,float uvScale){
        Matrix.setIdentityM(model,0);
        Matrix.translateM(model,0,x,y,z);
        if(rotY!=0) Matrix.rotateM(model,0,(float)Math.toDegrees(rotY),0,1,0);
        if(rotX!=0) Matrix.rotateM(model,0,(float)Math.toDegrees(rotX),1,0,0);
        Matrix.scaleM(model,0,sx,sy,sz);
        Matrix.multiplyMM(tmpM,0,vp,0,model,0);
        GLES20.glUniformMatrix4fv(uMVP,1,false,tmpM,0);
        GLES20.glUniformMatrix4fv(uModel,1,false,model,0);
        GLES20.glUniform3f(uTint,r,g,b);
        GLES20.glUniform1f(uUvScale,uvScale);
        GLES20.glActiveTexture(GLES20.GL_TEXTURE0);
        GLES20.glBindTexture(GLES20.GL_TEXTURE_2D,textures.get(tex));
        GLES20.glUniform1i(uTex,0);
        m.vb.position(0); GLES20.glEnableVertexAttribArray(aPos); GLES20.glVertexAttribPointer(aPos,3,GLES20.GL_FLOAT,false,32,m.vb);
        m.vb.position(3); GLES20.glEnableVertexAttribArray(aNorm); GLES20.glVertexAttribPointer(aNorm,3,GLES20.GL_FLOAT,false,32,m.vb);
        m.vb.position(6); GLES20.glEnableVertexAttribArray(aUV); GLES20.glVertexAttribPointer(aUV,2,GLES20.GL_FLOAT,false,32,m.vb);
        m.ib.position(0);
        GLES20.glDrawElements(GLES20.GL_TRIANGLES,m.indexCount,GLES20.GL_UNSIGNED_SHORT,m.ib);
    }

    // ===== interaction API (called from UI thread) =====
    public void toggleDoor(){
        World.Door d=world.nearestDoor(px,pz,3.2f);
        if(d==null){ msg("附近没有门"); return; }
        d.open=!d.open; d.target=d.open?1.85f:0f;
        d.collider.enabled=!d.open;
        msg((d.open?"打开":"关上")+d.name);
    }
    public void toggleVehicle(){
        if(inVehicle!=null){
            // exit beside car
            float s=(float)Math.sin(inVehicle.yaw), c=(float)Math.cos(inVehicle.yaw);
            px=inVehicle.x+c*2.2f; pz=inVehicle.z-s*2.2f; py=1.7f;
            inVehicle.speed=0; inVehicle=null; msg("已下车"); return;
        }
        World.Vehicle v=world.nearestVehicle(px,pz,3.5f);
        if(v==null){ msg("附近没有车"); return; }
        inVehicle=v; camX=v.x-(float)Math.sin(v.yaw)*9; camZ=v.z-(float)Math.cos(v.yaw)*9; camY=4.2f;
        msg("已上车："+v.name+"（油门/刹车/方向键驾驶）");
    }
    public void interactLoot(){
        World.Loot l=world.nearestLoot(px,pz,3.4f);
        if(l==null){ msg("附近没有可搜刮的物资"); return; }
        int got=0; long val=0;
        java.util.Iterator<SaveManager.Item> it=l.items.iterator();
        while(it.hasNext()){
            SaveManager.Item item=it.next();
            if(bagCells()+item.gw*item.gh>bagCols*bagRows) continue;
            bag.add(item.copy()); got++; val+=item.value;
            if(item.name.equals("医疗包")&&save!=null) save.meds.put("medkit",save.meds.getOrDefault("medkit",0)+1);
            if(item.name.equals("弹药盒")) reserve[slot]+=60;
            if(item.name.equals("绷带")&&save!=null) save.meds.put("bandage",save.meds.getOrDefault("bandage",0)+1);
            if(item.name.equals("止痛药")&&save!=null) save.meds.put("painkiller",save.meds.getOrDefault("painkiller",0)+1);
            it.remove();
            if(activeMission!=null&&"collect".equals(activeMission.type)){ missionCount++; if(missionCount>=activeMission.need) completeMission(); }
        }
        if(got==0){ msg("背包满了"); return; }
        if(l.items.isEmpty()) l.opened=true;
        msg("搜刮到 "+got+" 件，价值 ¥"+val);
        if(save!=null) save.save();
    }
    public int bagCells(){ int n=0; for(SaveManager.Item i:bag) n+=i.gw*i.gh; return n; }
    public long bagValue(){ long s=0; for(SaveManager.Item i:bag) s+=i.value; return s; }
    public void switchSlot(int i){ if(i>=0&&i<3){ slot=i; reloadT=0; } }
    public void doJump(){ if(onGround&&!fracture&&inVehicle==null){ vy=5.2f; onGround=false; } }
    public void doReload(){
        String id=slots[slot]; int cap=wMag(id);
        if("knife".equals(id)||reloadT>0||mag[slot]>=cap||reserve[slot]<=0) return;
        reloadT="mosin".equals(id)?2.8f:1.7f;
    }
    public void useMed(){
        if(save==null) return;
        if(bleed&&save.meds.getOrDefault("bandage",0)>0){ save.meds.put("bandage",save.meds.get("bandage")-1); bleed=false; msg("已用绷带止血"); }
        else if(fracture&&save.meds.getOrDefault("surgery",0)>0){ save.meds.put("surgery",save.meds.get("surgery")-1); fracture=false; msg("手术包治好骨折"); }
        else if(hp<100&&save.meds.getOrDefault("medkit",0)>0){ save.meds.put("medkit",save.meds.get("medkit")-1); hp=Math.min(100,hp+50); msg("医疗包 +50"); }
        else if(save.meds.getOrDefault("painkiller",0)>0){ save.meds.put("painkiller",save.meds.get("painkiller")-1); pain=0; msg("已服止痛药"); }
        else msg("没有合适的药品，去市场/医生处购买");
        save.save();
    }
    public void savePosition(){ if(save!=null){ save.playerX=px; save.playerZ=pz; save.hasPos=true; save.wanted=wanted; save.save(); } }

    private void update(float dt){
        // look
        if(lookDX!=0||lookDY!=0){
            float sm=(save!=null?save.sens:1.4f)*(ads?0.45f:1f);
            yaw-=lookDX*0.0042f*sm;
            pitch-=lookDY*0.0042f*sm*((save!=null&&save.invertY)?-1:1);
            pitch=Math.max(-1.4f,Math.min(1.4f,pitch));
            lookDX=0; lookDY=0;
        }
        // doors animate
        for(World.Door d:world.doors) d.angle=World.doorAngleStep(d.angle,d.target,dt);
        if(inVehicle!=null) updateDriving(dt); else updateOnFoot(dt);
        updatePeds(dt); updateTraffic(dt); updatePolice(dt); updateMission(dt);
        // prompt text
        String pr="";
        if(inVehicle!=null) pr="驾驶中 · 速度 "+Math.round(Math.abs(inVehicle.speed)*3.6f)+" km/h";
        else {
            World.Door d=world.nearestDoor(px,pz,3.2f);
            World.Vehicle v=world.nearestVehicle(px,pz,3.5f);
            World.Loot l=world.nearestLoot(px,pz,3.4f);
            if(d!=null) pr=(d.open?"关门":"开门")+"："+d.name;
            else if(v!=null) pr="上车："+v.name;
            else if(l!=null) pr="搜刮物资";
        }
        promptText=pr;
        if(bleed){ hp-=1.2f*dt; if(hp<=0){ respawnAtClinic(); } }
        pain=Math.max(0,pain-dt);
        gunKick*=0.8f;
    }
    private void updateOnFoot(float dt){
        float mx=joyX, mz=joyY;
        if(keyFwd) mz-=1; if(keyBack) mz+=1; if(keyLeft) mx-=1; if(keyRight) mx+=1;
        mx=Math.max(-1,Math.min(1,mx)); mz=Math.max(-1,Math.min(1,mz));
        if(save!=null&&save.invertMove) mz=-mz;
        boolean sprint=(sprintKey||joyY<-0.92f)&&stam>5&&mz<0&&!ads;
        float speed=(crouch?2.2f:sprint?8.5f:5f)*(fracture?0.6f:1f)*(ads?0.55f:1f)*("knife".equals(slots[slot])?1.15f:1f);
        if(sprint&&(mx!=0||mz!=0)) stam=Math.max(0,stam-18*dt); else stam=Math.min(100,stam+14*dt);
        float sin=(float)Math.sin(yaw), cos=(float)Math.cos(yaw);
        px+=(mx*cos+mz*sin)*speed*dt;
        pz+=(-mx*sin+mz*cos)*speed*dt;
        float[] pos={px,pz}; world.collide(pos,0.6f); px=pos[0]; pz=pos[1];
        px=Math.max(-97,Math.min(97,px)); pz=Math.max(-97,Math.min(97,pz));
        if(jumpKey){ doJump(); jumpKey=false; }
        vy-=14*dt; py+=vy*dt; float eye=crouch?1.1f:1.7f;
        if(py<=eye){ py=eye; vy=0; onGround=true; }
        if(mx!=0||mz!=0) walkT+=dt*(sprint?11:8);
        // shooting
        fireCd-=dt;
        if(reloadT>0){ reloadT-=dt; if(reloadT<=0){ int cap=wMag(slots[slot]); int need=cap-mag[slot]; int take=Math.min(need,reserve[slot]); mag[slot]+=take; reserve[slot]-=take; } }
        if(firing&&fireCd<=0&&reloadT<=0) shoot();
    }
    private void shoot(){
        String id=slots[slot]; float rate=wRate(id); float dmg=wDmg(id);
        boolean auto="akm".equals(id)||"m4a1".equals(id)||"mp5".equals(id);
        if("knife".equals(id)){
            fireCd=rate;
            for(World.Ped p:world.peds){ if(p.alive&&!p.down&&Math.hypot(px-p.x,pz-p.z)<2.2f) hitPed(p,dmg,false); }
            return;
        }
        if(mag[slot]<=0){ doReload(); firing=false; return; }
        mag[slot]--; fireCd=rate; gunKick=0.03f; pitch+=0.006f;
        if(!auto) firing=false;
        // hitscan: forward vector, find nearest ped within cone & range, else nothing (walls block simplified by distance check to colliders omitted)
        float fx=-(float)Math.sin(yaw)*(float)Math.cos(pitch), fz=-(float)Math.cos(yaw)*(float)Math.cos(pitch), fy=(float)Math.sin(pitch);
        World.Ped best=null; float bestD=1e9f; boolean bestHead=false;
        for(World.Ped p:world.peds){
            if(!p.alive||p.down) continue;
            float dx=p.x-px, dy=1.2f-py, dz=p.z-pz; float dist=(float)Math.sqrt(dx*dx+dy*dy+dz*dz);
            if(dist>90) continue;
            float dot=(dx*fx+dy*fy+dz*fz)/Math.max(0.001f,dist);
            if(dot>0.985f&&dist<bestD){ bestD=dist; best=p; bestHead=dot>0.995f; }
        }
        if(best!=null) hitPed(best,bestHead?dmg*2.2f:dmg,bestHead);
    }
    private void hitPed(World.Ped p,float dmg,boolean head){
        p.hp-=dmg; p.alert=5;
        if(p.hp<=0&&p.alive){ p.alive=false; p.down=true; p.downTimer=8; kills++; if(save!=null){save.statKills++; save.save();}
            if(!p.hostile){ wanted=Math.min(3,wanted+1); msg("⚠ 误伤平民，通缉 ★"+wanted); }
            else msg("击倒敌人");
        }
    }
    private void updateDriving(float dt){
        World.Vehicle v=inVehicle;
        float throttle=0;
        if(gas||keyFwd) throttle=1; if(keyBack) throttle=-1;
        boolean brk=brake;
        v.speed=World.vehicleStep(v.speed,throttle,brk,handbrake,v.maxSpeed(),v.accel(),dt);
        float steer=0; if(steerL||keyLeft) steer+=1; if(steerR||keyRight) steer-=1;
        v.steerVis=steer*0.5f;
        v.yaw=World.steerStep(v.yaw,v.speed,steer,dt,handbrake);
        float fx=(float)Math.sin(v.yaw), fz=(float)Math.cos(v.yaw);
        v.x+=fx*v.speed*dt; v.z+=fz*v.speed*dt;
        v.wheelRot+=v.speed*dt*2.5f;
        float[] pos={v.x,v.z}; float ox=v.x,oz=v.z; world.collide(pos,1.7f);
        if(pos[0]!=ox||pos[1]!=oz){ v.speed*=0.35f; }
        v.x=Math.max(-96,Math.min(96,v.x)); v.z=Math.max(-96,Math.min(96,v.z));
        px=v.x; pz=v.z; py=1.7f; yaw=v.yaw+(float)Math.PI; // face forward-ish for exit/minimap
        // hit pedestrians (non-graphic: they fall, get up later, wanted+1)
        for(World.Ped p:world.peds){
            if(p.alive&&!p.down&&Math.abs(v.speed)>3&&Math.hypot(v.x-p.x,v.z-p.z)<2.2f){
                p.down=true; p.downTimer=6; p.hp=Math.max(10,p.hp-30);
                if(!p.hostile){ wanted=Math.min(3,wanted+1); msg("⚠ 撞到行人（已倒地），通缉 ★"+wanted); }
                v.speed*=0.5f;
            }
        }
        // hit traffic cars: simple push/stop
        for(World.Vehicle o:world.vehicles){
            if(o==v) continue;
            if(Math.hypot(v.x-o.x,v.z-o.z)<3.4f){ v.speed*=0.4f; o.x+=(o.x-v.x)*0.05f; o.z+=(o.z-v.z)*0.05f; }
        }
    }
    private void updatePeds(float dt){
        for(World.Ped p:world.peds){
            if(p.down){ p.downTimer-=dt; if(p.downTimer<=0){ p.down=false; p.alive=true; p.hp=Math.max(30,p.hp); } continue; }
            if(!p.alive) continue;
            float dx=px-p.x, dz=pz-p.z; float dist=(float)Math.hypot(dx,dz);
            if(p.hostile&&dist<34&&inVehicle==null){
                p.yaw=(float)Math.atan2(dx,dz);
                if(dist>12){ p.x+=dx/dist*2.4f*dt; p.z+=dz/dist*2.4f*dt; }
                p.shootCd-=dt;
                if(p.shootCd<=0&&dist<30){ p.shootCd=0.8f+rnd.nextFloat()*0.7f;
                    if(rnd.nextFloat()<Math.max(0.08f,0.4f-dist*0.01f)) damagePlayer(5+rnd.nextFloat()*8); }
                p.walkPhase+=dt*8;
            } else {
                if(Math.hypot(p.wpX-p.x,p.wpZ-p.z)<1.5f){
                    // wander along sidewalks: pick nearby sidewalk point
                    float[][] pts={{-30,-6},{30,6},{-6,30},{6,-30},{-60,6},{60,-6},{-6,-60},{6,60},{-40,-6},{40,6}};
                    float[] t=pts[rnd.nextInt(pts.length)]; p.wpX=t[0]; p.wpZ=t[1];
                }
                float wx=p.wpX-p.x, wz=p.wpZ-p.z; float wl=(float)Math.hypot(wx,wz);
                if(wl>0.1f){ p.x+=wx/wl*1.5f*dt; p.z+=wz/wl*1.5f*dt; p.yaw=(float)Math.atan2(wx,wz); p.walkPhase+=dt*7; }
            }
            float[] pos={p.x,p.z}; world.collide(pos,0.5f); p.x=pos[0]; p.z=pos[1];
        }
    }
    private void updateTraffic(float dt){
        // rectangular loop: (40,2.5)->(40,-2.5)?? simple: drive along main roads, turn at intersections
        for(World.Vehicle v:world.vehicles){
            if(!v.traffic||v==inVehicle) continue;
            v.speed=8f;
            float fx=(float)Math.sin(v.yaw), fz=(float)Math.cos(v.yaw);
            v.x+=fx*v.speed*dt; v.z+=fz*v.speed*dt; v.wheelRot+=v.speed*dt*2.5f;
            // turn at ends / intersections (simple waypoint loop)
            float[][] loop={{40,2.5f},{40,-40},{-40,-40},{-40,2.5f}};
            float[] t=loop[v.wp%loop.length];
            float dx=t[0]-v.x, dz=t[1]-v.z;
            if(Math.hypot(dx,dz)<6) v.wp++;
            else { float target=(float)Math.atan2(dx,dz); float diff=target-v.yaw;
                while(diff>Math.PI) diff-=2*Math.PI; while(diff<-Math.PI) diff+=2*Math.PI;
                v.yaw+=Math.max(-1.2f*dt,Math.min(1.2f*dt,diff)); }
            if(Math.hypot(v.x-px,v.z-pz)<4) v.speed=0; // avoid player
        }
    }
    private void updatePolice(float dt){
        if(wanted<=0){ policeCar=null; bustedT=0; return; }
        if(policeCar==null){
            policeSpawnT-=dt;
            if(policeSpawnT<=0){
                policeCar=new World.Vehicle(); policeCar.type="police"; policeCar.name="警车"; policeCar.police=true;
                policeCar.r=0.9f;policeCar.g=0.9f;policeCar.b=0.92f;
                policeCar.x=px+40; policeCar.z=pz+40; policeSpawnT=5;
                msg("🚓 警察正在追你！甩掉或去联络人处交罚款");
            }
            return;
        }
        float tx=inVehicle!=null?inVehicle.x:px, tz=inVehicle!=null?inVehicle.z:pz;
        float dx=tx-policeCar.x, dz=tz-policeCar.z; float dist=(float)Math.hypot(dx,dz);
        policeCar.yaw=(float)Math.atan2(dx,dz);
        float spd=inVehicle!=null?Math.min(34,Math.abs(inVehicle.speed)+4):9;
        policeCar.speed=spd;
        policeCar.x+=(float)Math.sin(policeCar.yaw)*spd*dt; policeCar.z+=(float)Math.cos(policeCar.yaw)*spd*dt;
        policeCar.wheelRot+=spd*dt*2.5f;
        if(dist<4.5f){ bustedT+=dt; if(bustedT>3){
            int fine=800*wanted;
            if(save!=null){ save.currency=Math.max(0,save.currency-fine); save.save(); }
            msg("🚓 被警察拦下，罚款 ¥"+fine+"，通缉清除");
            wanted=0; policeCar=null; bustedT=0; if(inVehicle!=null) inVehicle.speed=0;
        }} else bustedT=Math.max(0,bustedT-dt);
        if(dist>120){ policeCar=null; policeSpawnT=4; }
    }
    private void updateMission(float dt){
        if(activeMission==null) return;
        float tx=markerX, tz=markerZ;
        float dist=(float)Math.hypot(px-tx,pz-tz);
        if("timed".equals(activeMission.type)){
            missionTimer-=dt;
            if(missionTimer<=0){ msg("任务失败：超时"); activeMission=null; markerOn=false; if(save!=null){save.activeMission="";save.save();} return; }
            if(dist<5) completeMission();
        } else if("deliver".equals(activeMission.type)||"taxi".equals(activeMission.type)){
            if(dist<5){
                if(missionStage==0){ missionStage=1; markerX=activeMission.tx2; markerZ=activeMission.tz2;
                    msg("已到达取货/接人点，前往目的地（黄色标记）"); }
                else completeMission();
            }
        }
        // collect handled in interactLoot
    }
    public void damagePlayer(float d){
        float red=armorLv==1?0.2f:armorLv==2?0.35f:armorLv==3?0.5f:0f;
        if(armorDur<=0) red=0; armorDur=Math.max(0,armorDur-d*0.6f);
        hp-=d*(1-red);
        if(rnd.nextFloat()<0.15f) bleed=true;
        if(rnd.nextFloat()<0.1f) fracture=true;
        pain=8;
        if(hp<=0) respawnAtClinic();
    }
    public String missionText(){
        if(activeMission==null) return "";
        String s="任务："+activeMission.name;
        if("timed".equals(activeMission.type)) s+=" · 剩余 "+Math.max(0,(int)missionTimer)+"秒";
        if("collect".equals(activeMission.type)) s+=" · 已收集 "+missionCount+"/"+activeMission.need;
        if("deliver".equals(activeMission.type)||"taxi".equals(activeMission.type)) s+=missionStage==0?" · 前往取货点":" · 前往目的地";
        return s;
    }
}
