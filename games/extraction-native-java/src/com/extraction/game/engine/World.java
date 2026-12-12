package com.extraction.game.engine;

import com.extraction.game.SaveManager;
import java.util.ArrayList;
import java.util.List;
import java.util.Random;

/** Open-world city district: geometry list, colliders, doors, vehicles, peds, loot.
 *  All buildings are enterable with hinged doors (no fake painted doors). */
public class World {
    public static class Box {
        public float x,y,z,sx,sy,sz,rotY,rotX; public int tex, mesh; public float r=1,g=1,b=1; public float uvScale=1;
        public Box(float x,float y,float z,float sx,float sy,float sz,int tex){this.x=x;this.y=y;this.z=z;this.sx=sx;this.sy=sy;this.sz=sz;this.tex=tex;}
    }
    public static class Collider {
        public float minX,maxX,minZ,maxZ; public boolean enabled=true;
        public Collider(float x,float z,float w,float d){minX=x-w/2;maxX=x+w/2;minZ=z-d/2;maxZ=z+d/2;}
    }
    public static class Door {
        public float hingeX,hingeZ,w=1.3f,h=2.15f,yawClosed; public float angle=0,target=0; public boolean open=false;
        public Collider collider; public String name="";
        public float centerX(){ return hingeX+(float)Math.cos(yawClosed+angle)*w/2; }
        public float centerZ(){ return hingeZ-(float)Math.sin(yawClosed+angle)*w/2; }
    }
    public static class Vehicle {
        public float x,z,yaw,speed=0,wheelRot=0,steerVis=0; public String type,name; public float r,g,b;
        public boolean traffic=false, police=false; public int wp=0; public float hp=100;
        public float maxSpeed(){ return "pickup".equals(type)?26f:"taxi".equals(type)?30f:32f; }
        public float accel(){ return "pickup".equals(type)?9f:12f; }
    }
    public static class Ped {
        public float x,z,yaw,hp=100,walkPhase=0,shootCd=0,alert=0; public boolean alive=true,hostile=false;
        public float wpX,wpZ; public float r,g,b; public boolean down=false; public float downTimer=0;
    }
    public static class Loot {
        public float x,z; public List<SaveManager.Item> items=new ArrayList<>(); public boolean opened=false;
    }
    public final List<Box> boxes=new ArrayList<>();
    public final List<Collider> colliders=new ArrayList<>();
    public final List<Door> doors=new ArrayList<>();
    public final List<Vehicle> vehicles=new ArrayList<>();
    public final List<Ped> peds=new ArrayList<>();
    public final List<Loot> loots=new ArrayList<>();
    public float clinicX=-22,clinicZ=-34, garageX=30,garageZ=34, policeX=-34,policeZ=30, shopX=24,shopZ=-24;
    private final Random rnd=new Random(42);

    /* ===== PURE_START (node-testable math, no Android deps) ===== */
    public static float doorAngleStep(float angle,float target,float dt){
        float speed=2.6f; // rad/s
        if(angle<target) return Math.min(target,angle+speed*dt);
        if(angle>target) return Math.max(target,angle-speed*dt);
        return angle;
    }
    /** Arcade vehicle step. throttle -1..1, returns new speed. */
    public static float vehicleStep(float speed,float throttle,boolean brake,boolean handbrake,float maxSpeed,float accel,float dt){
        if(brake){ speed-= (speed>0?22f:-8f)*dt; if(Math.abs(speed)<0.4f) speed=0; }
        else if(throttle>0){ speed+=accel*throttle*dt; }
        else if(throttle<0){ speed+= (speed>0.5f? -18f : -7f)*dt; } // brake then reverse
        else { speed-=speed*0.6f*dt; if(Math.abs(speed)<0.05f) speed=0; } // drag
        if(handbrake){ speed-=speed*2.2f*dt; }
        if(speed>maxSpeed) speed=maxSpeed;
        if(speed<-9f) speed=-9f;
        return speed;
    }
    public static float steerStep(float yaw,float speed,float steer,float dt,boolean handbrake){
        float grip=handbrake?1.7f:1.0f;
        float turn=steer*1.9f*grip*Math.min(1f,Math.abs(speed)/6f)*(speed<0?-1f:1f);
        return yaw+turn*dt;
    }
    /* ===== PURE_END ===== */

    private Box addBox(float x,float y,float z,float sx,float sy,float sz,int tex){
        Box b=new Box(x,y,z,sx,sy,sz,tex); boxes.add(b); return b;
    }
    private Box addBoxC(float x,float y,float z,float sx,float sy,float sz,int tex,float r,float g,float bl){
        Box b=addBox(x,y,z,sx,sy,sz,tex); b.r=r;b.g=g;b.b=bl; return b;
    }
    private Collider addCol(float x,float z,float w,float d){ Collider c=new Collider(x,z,w,d); colliders.add(c); return c; }

    public void build(){
        boxes.clear(); colliders.clear(); doors.clear(); vehicles.clear(); peds.clear(); loots.clear();
        // Ground handled by renderer (big plane). Roads + sidewalks as flat boxes.
        addRoad(0,0,200,10); addRoad(0,0,10,200);
        addRoad(-50,0,7,200); addRoad(50,0,7,200); addRoad(0,-50,200,7); addRoad(0,50,200,7);
        // sidewalks along main roads
        addWalk(0,-6.2f,200,2.2f); addWalk(0,6.2f,200,2.2f); addWalk(-6.2f,0,2.2f,200); addWalk(6.2f,0,2.2f,200);
        // center dashes
        for(int i=-9;i<=9;i++){ if(i==0) continue;
            addBoxC(i*10,0.06f,0,4,0.05f,0.45f,TextureGen.WHITE,1,1,1);
            addBoxC(0,0.06f,i*10,0.45f,0.05f,4,TextureGen.WHITE,1,1,1); }
        // boundary walls
        addBox(0,2.5f,-100,202,5,2,TextureGen.CONCRETE); addCol(0,-100,202,2);
        addBox(0,2.5f,100,202,5,2,TextureGen.CONCRETE); addCol(0,100,202,2);
        addBox(-100,2.5f,0,2,5,202,TextureGen.CONCRETE); addCol(-100,0,2,202);
        addBox(100,2.5f,0,2,5,202,TextureGen.CONCRETE); addCol(100,0,2,202);

        // Buildings (all enterable, all doors openable)
        buildHouse(-22,-20,10,8,4,TextureGen.BRICK,"民居A",0);
        buildHouse(22,-22,10,8,4,TextureGen.CONCRETE,"民居B",0);
        buildHouse(-24,20,9,7,3.6f,TextureGen.CONCRETE,"民居C",1);
        buildHouse(24,22,11,8,4.2f,TextureGen.BRICK,"民居D",1);
        buildHouse(-72,-20,10,8,4,TextureGen.BRICK,"民居E",2);
        buildHouse(72,-22,10,8,4,TextureGen.CONCRETE,"民居F",2);
        buildHouse(-72,20,11,8,4.2f,TextureGen.CONCRETE,"民居G",3);
        buildHouse(72,22,9,7,3.6f,TextureGen.BRICK,"民居H",3);
        buildHouse(-24,-72,10,8,4,TextureGen.CONCRETE,"民居I",0);
        buildHouse(24,72,10,8,4,TextureGen.BRICK,"民居J",1);
        buildHouse(-72,-72,10,8,4,TextureGen.BRICK,"民居K",2);
        buildHouse(72,72,10,8,4,TextureGen.CONCRETE,"民居L",3);
        // Special buildings
        buildHouse(shopX,shopZ,12,9,4.5f,TextureGen.CONCRETE,"商店",0);
        buildHouse(clinicX,clinicZ,11,8,4.2f,TextureGen.WHITE,"诊所",1);
        buildHouse(garageX,garageZ,13,10,4.5f,TextureGen.METAL,"车库",2);
        buildHouse(policeX,policeZ,11,8,4.2f,TextureGen.CONCRETE,"警局小站",3);
        buildWarehouse(0,-38);
        // Props
        makeContainer(-42,-62,0,0.25f,0.45f,0.7f); makeContainer(-42,-58.8f,0,0.7f,0.25f,0.2f);
        makeContainer(44,62,0,0.85f,0.45f,0.2f); makeContainer(70,-20,1,0.5f,0.55f,0.6f);
        makeCrate(-14,12,1.3f,0); makeCrate(15,-12,1.3f,0); makeCrate(32,8,1.2f,0); makeCrate(-33,-8,1.2f,0);
        makeBarrel(12,14,0.25f,0.45f,0.7f); makeBarrel(-16,-14,0.3f,0.5f,0.3f); makeBarrel(36,-30,0.85f,0.45f,0.2f);
        makeSandbags(10,-8,0.3f); makeSandbags(-12,28,1.1f); makeSandbags(34,30,-0.5f);
        makeLamp(5,5); makeLamp(-5,-5); makeLamp(24,-4); makeLamp(-24,4); makeLamp(4,30); makeLamp(-4,-30); makeLamp(40,40); makeLamp(-40,-40);
        float[][] trees={{-30,-30},{30,30},{-70,-30},{70,30},{-15,55},{15,-68},{62,-58},{-62,62},{0,78},{78,0},{-78,0},{-48,52},{48,-52}};
        for(float[] t:trees) makeTree(t[0],t[1],1f+rnd.nextFloat()*0.4f);
        for(int i=0;i<40;i++){ float gx=-92+rnd.nextFloat()*184, gz=-92+rnd.nextFloat()*184;
            if(Math.abs(gx)<7||Math.abs(gz)<7) continue; makeBush(gx,gz); }
        // Drivable parked vehicles
        addVehicle(-78,78,0.6f,"sedan","轿车",0.75f,0.78f,0.82f,false);
        addVehicle(28,30,0f,"pickup","皮卡",0.7f,0.3f,0.2f,false);
        addVehicle(18,-16,1.57f,"taxi","出租车",0.95f,0.8f,0.15f,false);
        addVehicle(-30,26,0f,"police","警车",0.9f,0.9f,0.92f,false);
        addVehicle(64,58,2.2f,"suv","SUV",0.25f,0.4f,0.25f,false);
        // Traffic cars (loop on main roads)
        addVehicle(-40,2.5f,0f,"sedan","车流",0.5f,0.55f,0.7f,true);
        addVehicle(40,-2.5f,3.14f,"sedan","车流",0.6f,0.5f,0.4f,true);
        addVehicle(2.5f,40,1.57f,"pickup","车流",0.45f,0.5f,0.45f,true);
        // Pedestrians on sidewalks
        for(int i=0;i<8;i++){
            Ped p=new Ped();
            float[][] spots={{-30,-6},{30,6},{-6,30},{6,-30},{-60,6},{60,-6},{-6,-60},{6,60}};
            p.x=spots[i][0]; p.z=spots[i][1]; p.wpX=p.x; p.wpZ=p.z;
            p.r=0.4f+rnd.nextFloat()*0.5f; p.g=0.4f+rnd.nextFloat()*0.5f; p.b=0.4f+rnd.nextFloat()*0.5f;
            p.hostile=(i>=6); // 2 hostile at far blocks
            if(p.hostile){ p.x=(i==6?-70:70); p.z=(i==6?-70:70); p.wpX=p.x; p.wpZ=p.z; }
            peds.add(p);
        }
        // Loot spots (inside buildings + warehouse)
        float[][] ls={{0,-38},{0,-44},{-22,-20},{22,-22},{shopX,shopZ},{clinicX,clinicZ},{-72,-20},{72,22},{-24,20},{24,22},{-42,-62},{44,62},{0,0},{-72,72}};
        for(int i=0;i<ls.length;i++) makeLoot(ls[i][0],ls[i][1],i<3);
    }
    private void addRoad(float x,float z,float w,float d){ Box b=addBox(x,0.03f,z,w,0.06f,d,TextureGen.ASPHALT); b.uvScale=Math.max(w,d)/8f; }
    private void addWalk(float x,float z,float w,float d){ Box b=addBox(x,0.05f,z,w,0.1f,d,TextureGen.SIDEWALK); b.uvScale=Math.max(w,d)/6f; }

    /** Enterable house: 4 walls with doorway gap on facing side, hinged door, roof, windows, furniture. face: 0=+Z 1=-Z 2=+X 3=-X */
    private void buildHouse(float x,float z,float w,float d,float h,int tex,String name,int face){
        float t=0.25f, doorW=1.4f, doorH=2.2f;
        // floor
        addBox(x,0.04f,z,w,0.08f,d,TextureGen.WOOD);
        // walls: build in local terms then rotate conceptually via face: simplify by always door on +Z, rotate whole house by face*90deg around center.
        // We implement rotation by transforming local offsets.
        float rot=face*(float)Math.PI/2;
        // helper to place wall segment: local (lx,lz,sx,sz) -> world
        // back wall (local z=-d/2)
        wallSeg(x,z,rot, 0,-d/2, w,t, h,tex);
        wallSeg(x,z,rot, -w/2,0, t,d, h,tex);
        wallSeg(x,z,rot,  w/2,0, t,d, h,tex);
        float segW=(w-doorW)/2;
        wallSeg(x,z,rot, -(doorW/2+segW/2), d/2, segW,t, h,tex);
        wallSeg(x,z,rot,  (doorW/2+segW/2), d/2, segW,t, h,tex);
        // lintel above door
        float[] lp=rotPt(x,z,rot,0,d/2);
        Box lin=addBox(lp[0],doorH+(h-doorH)/2,lp[1], (face%2==0?doorW:t), h-doorH, (face%2==0?t:doorW), tex);
        // roof: two slabs
        float slope=(float)Math.sqrt((d/2)*(d/2)+1.8*1.8)+0.5f;
        for(int s=-1;s<=1;s+=2){
            float[] rp=rotPt(x,z,rot,0,s*d/4);
            Box r=addBox(rp[0],h+0.9f,rp[1], (face%2==0?w+0.7f:slope),0.14f,(face%2==0?slope:w+0.7f), TextureGen.ROOF);
            if(face%2==0) r.rotX=s*(float)Math.atan2(1.8,d/2); else r.rotX=0;
            r.rotY=rot;
        }
        // windows (glass boxes on front/back)
        for(int s=-1;s<=1;s+=2){ for(float off:new float[]{-w/4,w/4}){
            float[] wp=rotPt(x,z,rot,off,s*(d/2+0.03f));
            Box win=addBox(wp[0],h*0.55f,wp[1], (face%2==0?1.1f:0.08f),1.1f,(face%2==0?0.08f:1.1f), TextureGen.GLASS);
            win.r=0.85f;win.g=0.95f;win.b=1f;
        }}
        // door (hinged at left edge of doorway, local)
        float[] hinge=rotPt(x,z,rot,-doorW/2,d/2);
        Door door=new Door(); door.hingeX=hinge[0]; door.hingeZ=hinge[1]; door.w=doorW; door.h=doorH;
        door.yawClosed=rot; door.name=name+"的门";
        // collider at doorway (world AABB approx)
        float[] dc=rotPt(x,z,rot,0,d/2);
        door.collider=addCol(dc[0],dc[1], face%2==0?doorW:0.4f, face%2==0?0.4f:doorW);
        doors.add(door);
        // furniture
        float[] tp=rotPt(x,z,rot,-w/4,0); addBox(tp[0],0.75f,tp[1],1.8f,0.08f,0.9f,TextureGen.WOOD); addCol(tp[0],tp[1],1.8f,0.9f);
        float[] cp=rotPt(x,z,rot,w/4,-d/4); addBox(cp[0],0.45f,cp[1],0.9f,0.9f,0.9f,TextureGen.WOOD); addCol(cp[0],cp[1],0.9f,0.9f);
        float[] sp=rotPt(x,z,rot,0,-d/2+0.35f); addBox(sp[0],0.8f,sp[1],2,1.6f,0.35f,TextureGen.METAL); addCol(sp[0],sp[1],2,0.4f);
    }
    private float[] rotPt(float cx,float cz,float rot,float lx,float lz){
        float c=(float)Math.cos(rot), s=(float)Math.sin(rot);
        return new float[]{cx+lx*c+lz*s, cz-lx*s+lz*c};
    }
    private void wallSeg(float cx,float cz,float rot,float lx,float lz,float sx,float sz,float h,int tex){
        float[] p=rotPt(cx,cz,rot,lx,lz);
        boolean swapped=Math.abs(Math.sin(rot))>0.5f;
        float wx=swapped?sz:sx, wz=swapped?sx:sz;
        addBox(p[0],h/2,p[1],wx,h,wz,tex);
        addCol(p[0],p[1],wx,wz);
    }
    private void buildWarehouse(float x,float z){
        float w=26,d=16,h=7,t=0.3f;
        addBox(x,h/2,z-d/2,w,h,t,TextureGen.METAL); addCol(x,z-d/2,w,t);
        addBox(x-w/2,h/2,z,t,h,d,TextureGen.METAL); addCol(x-w/2,z,t,d);
        addBox(x+w/2,h/2,z,t,h,d,TextureGen.METAL); addCol(x+w/2,z,t,d);
        float segW=(w-5)/2;
        addBox(x-(2.5f+segW/2),h/2,z+d/2,segW,h,t,TextureGen.METAL); addCol(x-(2.5f+segW/2),z+d/2,segW,t);
        addBox(x+2.5f+segW/2,h/2,z+d/2,segW,h,t,TextureGen.METAL); addCol(x+2.5f+segW/2,z+d/2,segW,t);
        addBox(x,3.6f+(h-3.6f)/2,z+d/2,5,h-3.6f,t,TextureGen.METAL);
        addBox(x,h+0.4f,z,w+1,0.25f,d+1,TextureGen.CONCRETE);
        addBox(x,0.05f,z,w,0.1f,d,TextureGen.CONCRETE);
        // big warehouse door (5m wide, hinged)
        Door door=new Door(); door.hingeX=x-2.5f; door.hingeZ=z+d/2; door.w=5; door.h=3.6f; door.yawClosed=0; door.name="仓库大门";
        door.collider=addCol(x,z+d/2,5,0.4f); doors.add(door);
        makeCrate(x-8,z-4,1.4f,0); makeCrate(x+7,z+3,1.4f,0); makeBarrel(x-4,z+4,0.7f,0.25f,0.2f); makeBarrel(x+9,z-3,0.25f,0.45f,0.7f);
    }
    private void makeContainer(float x,float z,int rot,float r,float g,float b){
        boolean sw=rot==1;
        Box m=addBoxC(x,1.3f,z, sw?2.4f:6,2.6f,sw?6:2.4f, TextureGen.METAL,r,g,b);
        addCol(x,z,sw?2.4f:6,sw?6:2.4f);
    }
    private void makeCrate(float x,float z,float s,float y){
        addBox(x,y+s/2,z,s,s,s,TextureGen.WOOD); addCol(x,z,s,s);
    }
    private void makeBarrel(float x,float z,float r,float g,float b){
        Box m=addBoxC(x,0.48f,z,0.7f,0.95f,0.7f,TextureGen.METAL,r,g,b); m.mesh=1; addCol(x,z,0.7f,0.7f);
    }
    private void makeSandbags(float x,float z,float rot){
        for(int row=0;row<3;row++) for(int i=0;i<4;i++){
            float lx=-1.3f+i*0.88f+(row%2)*0.3f;
            float c=(float)Math.cos(rot),s=(float)Math.sin(rot);
            Box b=addBoxC(x+lx*c,0.16f+row*0.3f,z-lx*s,0.85f,0.3f,0.45f,TextureGen.DIRT,0.85f,0.78f,0.6f); b.rotY=rot;
        }
        addCol(x,z,3.8f,0.6f);
    }
    private void makeLamp(float x,float z){
        Box pole=addBoxC(x,2.2f,z,0.16f,4.4f,0.16f,TextureGen.METAL,0.25f,0.25f,0.28f); pole.mesh=1; addCol(x,z,0.25f,0.25f);
        addBoxC(x+0.5f,4.35f,z,1.1f,0.08f,0.08f,TextureGen.METAL,0.25f,0.25f,0.28f);
        addBoxC(x+1,4.28f,z,0.5f,0.12f,0.24f,TextureGen.WHITE,1.2f,1.15f,0.8f);
    }
    private void makeTree(float x,float z,float s){
        Box trunk=addBoxC(x,0.9f*s,z,0.4f*s,1.8f*s,0.4f*s,TextureGen.WOOD,0.5f,0.38f,0.28f); trunk.mesh=1; addCol(x,z,0.5f,0.5f);
        float[][] f={{0,2.5f,0,1.25f},{0.6f,2.1f,0.3f,0.9f},{-0.6f,2.2f,-0.3f,0.95f}};
        for(int i=0;i<f.length;i++){ Box leaf=addBoxC(x+f[i][0]*s,f[i][1]*s,z+f[i][2]*s,f[i][3]*2*s,f[i][3]*2*s,f[i][3]*2*s,TextureGen.GRASS,0.55f,0.75f,0.45f); leaf.mesh=3; }
    }
    private void makeBush(float x,float z){
        Box b=addBoxC(x,0.42f,z,1.3f,0.9f,1.3f,TextureGen.GRASS,0.6f,0.8f,0.5f); b.mesh=3;
    }
    private void addVehicle(float x,float z,float yaw,String type,String name,float r,float g,float b,boolean traffic){
        Vehicle v=new Vehicle(); v.x=x;v.z=z;v.yaw=yaw;v.type=type;v.name=name;v.r=r;v.g=g;v.b=b;v.traffic=traffic;
        v.police="police".equals(type); vehicles.add(v);
    }
    private void makeLoot(float x,float z,boolean rich){
        Loot l=new Loot(); l.x=x;l.z=z;
        String[][] pool={{"显卡","8500","1.2","2","1","3","🖥️"},{"金条","12000","1","1","1","4","🪙"},{"现金","3000","0.2","1","1","1","💵"},
            {"医疗包","800","0.5","1","1","1","🩹"},{"弹药盒","600","0.8","1","1","0","🧰"},{"军用手表","4500","0.2","1","1","2","⌚"},
            {"电子元件","1500","0.4","1","1","1","🔌"},{"罐头食品","200","0.5","1","1","0","🥫"},{"加密U盘","6000","0.1","1","1","3","💾"},
            {"机密文件","20000","0.3","2","2","4","📁"},{"夜视仪","9500","0.8","2","1","3","🥽"},{"古董花瓶","15000","2","2","2","4","🏺"}};
        int n=1+rnd.nextInt(3);
        for(int i=0;i<n;i++){
            String[] s;
            if(rich&&rnd.nextFloat()<0.5f){ String[][] rares={pool[0],pool[1],pool[8],pool[9],pool[10],pool[11]}; s=rares[rnd.nextInt(rares.length)]; }
            else s=pool[rnd.nextInt(pool.length)];
            l.items.add(new SaveManager.Item(s[0],Integer.parseInt(s[1]),Double.parseDouble(s[2]),Integer.parseInt(s[3]),Integer.parseInt(s[4]),Integer.parseInt(s[5]),s[6]));
        }
        loots.add(l);
    }
    public void collide(float[] pos,float r){
        for(Collider c:colliders){
            if(!c.enabled) continue;
            if(pos[0]>c.minX-r&&pos[0]<c.maxX+r&&pos[1]>c.minZ-r&&pos[1]<c.maxZ+r){
                float dl=pos[0]-(c.minX-r), dr=(c.maxX+r)-pos[0], dn=pos[1]-(c.minZ-r), df=(c.maxZ+r)-pos[1];
                float m=Math.min(Math.min(dl,dr),Math.min(dn,df));
                if(m==dl) pos[0]=c.minX-r; else if(m==dr) pos[0]=c.maxX+r; else if(m==dn) pos[1]=c.minZ-r; else pos[1]=c.maxZ+r;
            }
        }
    }
    public Door nearestDoor(float x,float z,float maxDist){
        Door best=null; float bd=maxDist;
        for(Door d:doors){ float dist=(float)Math.hypot(x-d.centerX(),z-d.centerZ()); if(dist<bd){bd=dist;best=d;} }
        return best;
    }
    public Vehicle nearestVehicle(float x,float z,float maxDist){
        Vehicle best=null; float bd=maxDist;
        for(Vehicle v:vehicles){ if(v.traffic) continue; float dist=(float)Math.hypot(x-v.x,z-v.z); if(dist<bd){bd=dist;best=v;} }
        return best;
    }
    public Loot nearestLoot(float x,float z,float maxDist){
        Loot best=null; float bd=maxDist;
        for(Loot l:loots){ if(l.opened||l.items.isEmpty()) continue; float dist=(float)Math.hypot(x-l.x,z-l.z); if(dist<bd){bd=dist;best=l;} }
        return best;
    }
}
