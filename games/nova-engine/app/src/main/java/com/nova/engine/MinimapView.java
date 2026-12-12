package com.nova.engine;

import android.content.Context;
import android.graphics.Canvas;
import android.graphics.Color;
import android.graphics.Paint;
import android.graphics.Path;
import android.view.View;
import org.json.JSONArray;
import org.json.JSONObject;

/** GTA-style minimap (Canvas overlay) fed by native state JSON.
 *  NOVA convention: forward=(sin yaw, cos yaw). Map: world +X -> right, world +Z -> down. */
public class MinimapView extends View {
    public volatile JSONObject state;
    private final Paint p=new Paint(Paint.ANTI_ALIAS_FLAG);
    public MinimapView(Context c){ super(c); }
    @Override protected void onDraw(Canvas cv){
        super.onDraw(cv);
        int w=getWidth(), h=getHeight(); if(w==0||state==null) return;
        float cx=w/2f, cy=h/2f, R=Math.min(w,h)/2f-4;
        p.setStyle(Paint.Style.FILL); p.setColor(Color.argb(150,20,28,22));
        cv.drawCircle(cx,cy,R,p);
        p.setStyle(Paint.Style.STROKE); p.setStrokeWidth(3); p.setColor(Color.argb(200,255,255,255));
        cv.drawCircle(cx,cy,R,p);
        float scale=R/320f; // 0.9: 1:1 HK map, local ~640m view; distant blips clamp to edge
        float px=(float)state.optDouble("px",0), pz=(float)state.optDouble("pz",0);
        p.setStyle(Paint.Style.FILL); p.setColor(Color.argb(180,120,125,130));
        // 0.9 HK: harbour band + main roads (world coords, meters)
        p.setColor(Color.argb(170,40,90,150));
        { float hx=cx+(0-px)*scale, hz=cy+(0-pz)*scale; cv.drawRect(cx-R,hz-500*scale,cx+R,hz+500*scale,p); }
        p.setStyle(Paint.Style.FILL); p.setColor(Color.argb(180,120,125,130));
        drawRoad(cv,cx,cy,scale,px,pz,0,545,2800,12); drawRoad(cv,cx,cy,scale,px,pz,0,-545,2800,12);
        drawRoad(cv,cx,cy,scale,px,pz,0,0,14,2800);
        drawRoad(cv,cx,cy,scale,px,pz,0,-850,2800,10); drawRoad(cv,cx,cy,scale,px,pz,0,850,2800,10);
        drawRoad(cv,cx,cy,scale,px,pz,-400,-1050,10,1100); drawRoad(cv,cx,cy,scale,px,pz,400,-1050,10,1100);
        blip(cv,cx,cy,scale,px,pz,0,-860,Color.rgb(90,220,120),"shop");       // gun shop Mong Kok
        blip(cv,cx,cy,scale,px,pz,420,580,Color.rgb(240,90,90),"clinic");     // Wan Chai clinic
        blip(cv,cx,cy,scale,px,pz,-560,-860,Color.rgb(100,170,255),"dealer"); // SSP car dealer
        blip(cv,cx,cy,scale,px,pz,120,-600,Color.rgb(150,180,255),"police");  // TST police
        blip(cv,cx,cy,scale,px,pz,40,-600,Color.rgb(255,150,200),"clothes");  // TST clothes
        blip(cv,cx,cy,scale,px,pz,-160,-620,Color.rgb(150,255,200),"safe");   // TST safehouse
        blip(cv,cx,cy,scale,px,pz,-600,-860,Color.rgb(255,190,90),"garage");  // SSP garage
        blip(cv,cx,cy,scale,px,pz,-80,-580,Color.rgb(240,120,120),"pharmacy");// TST pharmacy
        blip(cv,cx,cy,scale,px,pz,0,620,Color.rgb(120,230,160),"shop");       // Central store
        // 0.9 district labels (drawn when in local view)
        p.setColor(Color.argb(200,255,255,255)); p.setTextSize(17); p.setTextAlign(Paint.Align.CENTER);
        districtLabel(cv,cx,cy,scale,px,pz,0,-620,"尖沙咀");
        districtLabel(cv,cx,cy,scale,px,pz,0,620,"中環");
        districtLabel(cv,cx,cy,scale,px,pz,430,600,"灣仔");
        districtLabel(cv,cx,cy,scale,px,pz,0,-870,"旺角");
        districtLabel(cv,cx,cy,scale,px,pz,-610,-870,"深水埗");
        districtLabel(cv,cx,cy,scale,px,pz,150,1000,"山頂");
        districtLabel(cv,cx,cy,scale,px,pz,500,-1350,"獅子山");
        districtLabel(cv,cx,cy,scale,px,pz,800,600,"銅鑼灣");
        districtLabel(cv,cx,cy,scale,px,pz,0,0,"維多利亞港");
        JSONArray vs=state.optJSONArray("vehicles");
        if(vs!=null) for(int i=0;i<vs.length();i++){
            JSONArray v=vs.optJSONArray(i); if(v==null) continue;
            blip(cv,cx,cy,scale,px,pz,(float)v.optDouble(0),(float)v.optDouble(1),Color.rgb(230,230,230),"");
        }
        JSONArray pol=state.optJSONArray("police");
        if(pol!=null&&state.optInt("wanted",0)>0) blip(cv,cx,cy,scale,px,pz,(float)pol.optDouble(0),(float)pol.optDouble(1),Color.rgb(80,120,255),"police");
        JSONArray peds=state.optJSONArray("peds");
        if(peds!=null) for(int i=0;i<peds.length();i++){
            JSONArray pd=peds.optJSONArray(i); if(pd==null) continue;
            if(pd.optInt(2)==1) blip(cv,cx,cy,scale,px,pz,(float)pd.optDouble(0),(float)pd.optDouble(1),Color.rgb(240,80,80),"hostile");
        }
        if(state.optInt("markerOn",0)==1) blip(cv,cx,cy,scale,px,pz,(float)state.optDouble("markerX",0),(float)state.optDouble("markerZ",0),Color.rgb(255,210,60),"mission");
        if(state.optInt("wpOn",0)==1){ // 0.9.3 waypoint cross (cyan); 0.9.4 + route line + edge arrow
            float wx2=cx+((float)state.optDouble("wpX",0)-px)*scale, wy2=cy+((float)state.optDouble("wpZ",0)-pz)*scale;
            float dx=wx2-cx, dy=wy2-cy; float dd=(float)Math.hypot(dx,dy); float RR=Math.min(w,h)/2f-10;
            boolean offMap=dd>RR;
            if(offMap){ wx2=cx+dx/dd*RR; wy2=cy+dy/dd*RR; }
            p.setStyle(Paint.Style.STROKE); p.setStrokeWidth(3); p.setColor(Color.argb(160,80,220,255));
            cv.drawLine(cx,cy,wx2,wy2,p); // route guide line
            p.setColor(Color.rgb(80,220,255));
            if(offMap){ // arrowhead at the rim pointing toward the waypoint
                float ang=(float)Math.atan2(dy,dx);
                Path ap=new Path();
                ap.moveTo(wx2+(float)Math.cos(ang)*13, wy2+(float)Math.sin(ang)*13);
                ap.lineTo(wx2+(float)Math.cos(ang+2.5f)*10, wy2+(float)Math.sin(ang+2.5f)*10);
                ap.lineTo(wx2+(float)Math.cos(ang-2.5f)*10, wy2+(float)Math.sin(ang-2.5f)*10);
                ap.close(); p.setStyle(Paint.Style.FILL); cv.drawPath(ap,p);
            } else {
                cv.drawCircle(wx2,wy2,9,p); cv.drawLine(wx2-12,wy2,wx2+12,wy2,p); cv.drawLine(wx2,wy2-12,wx2,wy2+12,p);
                p.setStyle(Paint.Style.FILL);
            }
        }
        p.setStyle(Paint.Style.FILL); p.setColor(Color.WHITE); p.setTextSize(20); p.setTextAlign(Paint.Align.CENTER);
        cv.drawText("N",cx,cy-R+22,p);
        // player arrow: forward=(sin yaw, cos yaw); map angle from north clockwise
        float yaw=(float)state.optDouble("yaw",0);
        float mapAng=(float)Math.atan2(Math.sin(yaw),-Math.cos(yaw));
        // Note: world +Z is DOWN on map, north = -Z. Forward (sin,cos): north component = -cos.
        Path path=new Path();
        float ax=cx+(float)Math.sin(mapAng)*12, ay=cy-(float)Math.cos(mapAng)*12;
        float lx=cx+(float)Math.sin(mapAng+2.5f)*9, ly=cy-(float)Math.cos(mapAng+2.5f)*9;
        float rx=cx+(float)Math.sin(mapAng-2.5f)*9, ry=cy-(float)Math.cos(mapAng-2.5f)*9;
        path.moveTo(ax,ay); path.lineTo(lx,ly); path.lineTo(rx,ry); path.close();
        p.setColor(Color.rgb(255,233,168)); cv.drawPath(path,p);
    }
    private void drawRoad(Canvas cv,float cx,float cy,float s,float px,float pz,float wx,float wz,float ww,float wd){
        float left=cx+(wx-ww/2-px)*s, top=cy+(wz-wd/2-pz)*s;
        cv.drawRect(left,top,left+ww*s,top+wd*s,p);
    }
    /** 0.8: distinct blip shapes per kind (circle=shop, cross=clinic, capsule=pharmacy,
     *  star=police, square=garage/dealer, house=safehouse, shirt=clothes, diamond=mission,
     *  triangle=hostile, dot=vehicle). Edge-clamped blips stay small dots. */
    private void blip(Canvas cv,float cx,float cy,float s,float px,float pz,float wx,float wz,int color,String kind){
        float x=cx+(wx-px)*s, y=cy+(wz-pz)*s;
        float dx=x-cx, dy=y-cy; float d=(float)Math.hypot(dx,dy); float R=Math.min(getWidth(),getHeight())/2f-10;
        boolean edge=false;
        if(d>R){ x=cx+dx/d*R; y=cy+dy/d*R; edge=true; }
        boolean labeled = kind!=null&&kind.length()>0;
        float rad = edge?4f:(labeled?8f:4.5f);
        p.setStyle(Paint.Style.FILL); p.setColor(color);
        if(edge||!labeled){ cv.drawCircle(x,y,rad,p); return; }
        Path path=new Path();
        if(kind.equals("clinic")){
            cv.drawRect(x-2.5f,y-8,x+2.5f,y+8,p); cv.drawRect(x-8,y-2.5f,x+8,y+2.5f,p);
        } else if(kind.equals("pharmacy")){
            cv.save(); cv.rotate(-35,x,y);
            cv.drawRoundRect(new android.graphics.RectF(x-9,y-4.5f,x+9,y+4.5f),4.5f,4.5f,p);
            p.setColor(Color.WHITE); cv.drawRect(x,y-4.5f,x+9,y+4.5f,p);
            cv.restore();
        } else if(kind.equals("police")){
            for(int i=0;i<10;i++){ double a=-Math.PI/2+i*Math.PI/5; float r=(i%2==0)?10f:4.5f;
                float sx=x+(float)Math.cos(a)*r, sy=y+(float)Math.sin(a)*r;
                if(i==0) path.moveTo(sx,sy); else path.lineTo(sx,sy); }
            path.close(); cv.drawPath(path,p);
        } else if(kind.equals("garage")||kind.equals("dealer")){
            cv.drawRect(x-7,y-7,x+7,y+7,p);
            p.setColor(Color.BLACK); p.setTextSize(11); p.setTextAlign(Paint.Align.CENTER);
            cv.drawText(kind.equals("garage")?"库":"车",x,y+4,p);
        } else if(kind.equals("safe")){
            path.moveTo(x,y-9); path.lineTo(x+8,y-1); path.lineTo(x+5,y-1); path.lineTo(x+5,y+7);
            path.lineTo(x-5,y+7); path.lineTo(x-5,y-1); path.lineTo(x-8,y-1); path.close(); cv.drawPath(path,p);
        } else if(kind.equals("clothes")){
            path.moveTo(x-3,y-8); path.lineTo(x+3,y-8); path.lineTo(x+9,y-3); path.lineTo(x+5,y+1);
            path.lineTo(x+5,y+8); path.lineTo(x-5,y+8); path.lineTo(x-5,y+1); path.lineTo(x-9,y-3); path.close(); cv.drawPath(path,p);
        } else if(kind.equals("mission")){
            path.moveTo(x,y-10); path.lineTo(x+7,y); path.lineTo(x,y+10); path.lineTo(x-7,y); path.close(); cv.drawPath(path,p);
            p.setColor(Color.BLACK); p.setTextSize(13); p.setTextAlign(Paint.Align.CENTER); cv.drawText("!",x,y+5,p);
        } else if(kind.equals("hostile")){
            path.moveTo(x,y-8); path.lineTo(x+7,y+6); path.lineTo(x-7,y+6); path.close(); cv.drawPath(path,p);
        } else { // shop
            cv.drawCircle(x,y,rad,p);
            p.setColor(Color.BLACK); p.setTextSize(13); p.setTextAlign(Paint.Align.CENTER); cv.drawText("$",x,y+5,p);
        }
    }

    private void districtLabel(Canvas cv,float cx,float cy,float scale,float px,float pz,float wx,float wz,String name){
        float x=cx+(wx-px)*scale, y=cy+(wz-pz)*scale;
        float R=Math.min(getWidth(),getHeight())/2f-4;
        if(Math.abs(x-cx)>R-24||Math.abs(y-cy)>R-14) return;
        cv.drawText(name,x,y,p);
    }
}
