package com.extraction.game;

import android.content.Context;
import android.graphics.Canvas;
import android.graphics.Color;
import android.graphics.Paint;
import android.graphics.Path;
import android.view.View;
import com.extraction.game.engine.GameRenderer;
import com.extraction.game.engine.World;

/** GTA-style minimap (Canvas overlay): roads, player arrow, blips. */
public class MinimapView extends View {
    public GameRenderer renderer;
    private final Paint p=new Paint(Paint.ANTI_ALIAS_FLAG);
    public MinimapView(Context c){ super(c); }
    @Override protected void onDraw(Canvas cv){
        super.onDraw(cv);
        int w=getWidth(), h=getHeight(); if(w==0||renderer==null) return;
        float cx=w/2f, cy=h/2f, R=Math.min(w,h)/2f-4;
        // bg circle
        p.setStyle(Paint.Style.FILL); p.setColor(Color.argb(150,20,28,22));
        cv.drawCircle(cx,cy,R,p);
        p.setStyle(Paint.Style.STROKE); p.setStrokeWidth(3); p.setColor(Color.argb(200,255,255,255));
        cv.drawCircle(cx,cy,R,p);
        float scale=R/95f; // world 200 -> map
        float px=renderer.px, pz=renderer.pz;
        // roads
        p.setStyle(Paint.Style.FILL); p.setColor(Color.argb(180,120,125,130));
        drawRoad(cv,cx,cy,scale,px,pz,0,0,200,10); drawRoad(cv,cx,cy,scale,px,pz,0,0,10,200);
        drawRoad(cv,cx,cy,scale,px,pz,-50,0,7,200); drawRoad(cv,cx,cy,scale,px,pz,50,0,7,200);
        drawRoad(cv,cx,cy,scale,px,pz,0,-50,200,7); drawRoad(cv,cx,cy,scale,px,pz,0,50,200,7);
        // blips
        World wld=renderer.world;
        blip(cv,cx,cy,scale,px,pz,wld.shopX,wld.shopZ,Color.rgb(90,220,120),"$");
        blip(cv,cx,cy,scale,px,pz,wld.clinicX,wld.clinicZ,Color.rgb(240,90,90),"+");
        blip(cv,cx,cy,scale,px,pz,wld.garageX,wld.garageZ,Color.rgb(100,170,255),"车");
        blip(cv,cx,cy,scale,px,pz,wld.policeX,wld.policeZ,Color.rgb(150,180,255),"警");
        for(World.Vehicle v:wld.vehicles){ if(!v.traffic) blip(cv,cx,cy,scale,px,pz,v.x,v.z,Color.rgb(230,230,230),""); }
        if(renderer.markerOn) blip(cv,cx,cy,scale,px,pz,renderer.markerX,renderer.markerZ,Color.rgb(255,210,60),"!");
        // north
        p.setStyle(Paint.Style.FILL); p.setColor(Color.WHITE); p.setTextSize(20); p.setTextAlign(Paint.Align.CENTER);
        cv.drawText("N",cx,cy-R+22,p);
        // player arrow (rotate by yaw: forward = (-sin,-cos) on foot; vehicle forward=(sin,cos))
        float ang;
        if(renderer.inVehicle!=null) ang=(float)Math.atan2(Math.sin(renderer.inVehicle.yaw),Math.cos(renderer.inVehicle.yaw));
        else ang=(float)Math.atan2(-Math.sin(renderer.yaw),-Math.cos(renderer.yaw));
        // map: world +X -> right, world +Z -> down. angle from north clockwise:
        float mapAng=(float)Math.atan2(Math.sin(ang),-Math.cos(ang));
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
        if(d>R){ x=cx+dx/d*R; y=cy+dy/d*R; }
        p.setStyle(Paint.Style.FILL); p.setColor(color); cv.drawCircle(x,y,9,p);
        if(label!=null&&label.length()>0){ p.setColor(Color.BLACK); p.setTextSize(13); p.setTextAlign(Paint.Align.CENTER); cv.drawText(label,x,y+5,p); }
    }
}
