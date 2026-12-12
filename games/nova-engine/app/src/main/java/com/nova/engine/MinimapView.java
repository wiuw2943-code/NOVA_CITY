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
        float scale=R/70f; // 0.7: wider view (140m district) so blips spread instead of piling at the edge
        float px=(float)state.optDouble("px",0), pz=(float)state.optDouble("pz",0);
        p.setStyle(Paint.Style.FILL); p.setColor(Color.argb(180,120,125,130));
        drawRoad(cv,cx,cy,scale,px,pz,0,0,140,10); drawRoad(cv,cx,cy,scale,px,pz,0,0,10,140);
        drawRoad(cv,cx,cy,scale,px,pz,-35,0,7,140); drawRoad(cv,cx,cy,scale,px,pz,35,0,7,140);
        drawRoad(cv,cx,cy,scale,px,pz,0,-35,140,7); drawRoad(cv,cx,cy,scale,px,pz,0,35,140,7);
        blip(cv,cx,cy,scale,px,pz,16,-16,Color.rgb(90,220,120),"$");
        blip(cv,cx,cy,scale,px,pz,-32,2,Color.rgb(240,90,90),"+");
        blip(cv,cx,cy,scale,px,pz,32,-4,Color.rgb(100,170,255),"车");
        blip(cv,cx,cy,scale,px,pz,2,-32,Color.rgb(150,180,255),"警");
        blip(cv,cx,cy,scale,px,pz,-4,34,Color.rgb(255,150,200),"衣");
        blip(cv,cx,cy,scale,px,pz,-48,-32,Color.rgb(150,255,200),"安");
        blip(cv,cx,cy,scale,px,pz,34,32,Color.rgb(255,190,90),"库");
        blip(cv,cx,cy,scale,px,pz,48,20,Color.rgb(240,120,120),"药");
        JSONArray vs=state.optJSONArray("vehicles");
        if(vs!=null) for(int i=0;i<vs.length();i++){
            JSONArray v=vs.optJSONArray(i); if(v==null) continue;
            blip(cv,cx,cy,scale,px,pz,(float)v.optDouble(0),(float)v.optDouble(1),Color.rgb(230,230,230),"");
        }
        JSONArray pol=state.optJSONArray("police");
        if(pol!=null&&state.optInt("wanted",0)>0) blip(cv,cx,cy,scale,px,pz,(float)pol.optDouble(0),(float)pol.optDouble(1),Color.rgb(80,120,255),"警");
        JSONArray peds=state.optJSONArray("peds");
        if(peds!=null) for(int i=0;i<peds.length();i++){
            JSONArray pd=peds.optJSONArray(i); if(pd==null) continue;
            if(pd.optInt(2)==1) blip(cv,cx,cy,scale,px,pz,(float)pd.optDouble(0),(float)pd.optDouble(1),Color.rgb(240,80,80),"");
        }
        if(state.optInt("markerOn",0)==1) blip(cv,cx,cy,scale,px,pz,(float)state.optDouble("markerX",0),(float)state.optDouble("markerZ",0),Color.rgb(255,210,60),"!");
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
    private void blip(Canvas cv,float cx,float cy,float s,float px,float pz,float wx,float wz,int color,String label){
        float x=cx+(wx-px)*s, y=cy+(wz-pz)*s;
        float dx=x-cx, dy=y-cy; float d=(float)Math.hypot(dx,dy); float R=Math.min(getWidth(),getHeight())/2f-10;
        boolean edge=false;
        if(d>R){ x=cx+dx/d*R; y=cy+dy/d*R; edge=true; }
        // 0.7: edge-clamped blips draw small without labels (no more label pile-up at rim);
        // unlabeled blips (vehicles/peds) are smaller dots.
        float rad = edge?4f:((label!=null&&label.length()>0)?7f:4.5f);
        p.setStyle(Paint.Style.FILL); p.setColor(color); cv.drawCircle(x,y,rad,p);
        if(!edge&&label!=null&&label.length()>0){ p.setColor(Color.BLACK); p.setTextSize(13); p.setTextAlign(Paint.Align.CENTER); cv.drawText(label,x,y+5,p); }
    }
}
