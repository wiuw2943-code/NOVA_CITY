package com.nova.engine;

import android.content.Context;
import android.graphics.Canvas;
import android.graphics.Color;
import android.graphics.Paint;
import android.graphics.Path;
import android.view.MotionEvent;
import android.view.View;
import org.json.JSONObject;

/** 0.9.3 full-screen map: Hong Kong Island + Kowloon + Victoria Harbour (1:1 m).
 *  North-up: world -Z is up. Tap sets a waypoint (callback to MainActivity).
 *  World extents: x -1500..1500, z -1650..1750 (engine clamp bounds). */
public class MapView extends View {
    public volatile JSONObject state;
    public interface OnWaypoint { void onWaypoint(float wx, float wz); }
    public OnWaypoint listener;
    private final Paint p = new Paint(Paint.ANTI_ALIAS_FLAG);
    static final float X0=-1500, X1=1500, Z0=-1650, Z1=1750;
    public MapView(Context c){ super(c); }

    private float sx(float wx){ return (wx-X0)/(X1-X0)*getWidth(); }
    private float sy(float wz){ return (wz-Z0)/(Z1-Z0)*getHeight(); }
    private float wx(float px){ return X0 + px/getWidth()*(X1-X0); }
    private float wz(float py){ return Z0 + py/getHeight()*(Z1-Z0); }

    @Override protected void onDraw(Canvas cv){
        super.onDraw(cv);
        int w=getWidth(), h=getHeight(); if(w==0) return;
        // land
        p.setStyle(Paint.Style.FILL); p.setColor(Color.rgb(38,58,40)); cv.drawRect(0,0,w,h,p);
        // harbour band z -500..500
        p.setColor(Color.rgb(30,80,140)); cv.drawRect(0,sy(-500),w,sy(500),p);
        // roads
        p.setColor(Color.rgb(120,125,130));
        road(cv,0,545,2800,12); road(cv,0,-545,2800,12); road(cv,0,0,14,2800);
        road(cv,0,-850,2800,10); road(cv,0,850,2800,10);
        road(cv,-400,-1050,10,1100); road(cv,400,-1050,10,1100);
        road(cv,0,1050,2800,10); road(cv,0,-1250,2800,10);
        // bridge
        p.setColor(Color.rgb(200,200,200)); cv.drawRect(sx(-7),sy(-500),sx(7),sy(500),p);
        // district labels
        p.setColor(Color.WHITE); p.setTextSize(26); p.setTextAlign(Paint.Align.CENTER);
        p.setShadowLayer(4,0,2,Color.BLACK);
        label(cv,0,-620,"尖沙咀"); label(cv,0,620,"中環"); label(cv,430,600,"灣仔");
        label(cv,0,-870,"旺角"); label(cv,-610,-870,"深水埗"); label(cv,150,1000,"山頂");
        label(cv,500,-1350,"獅子山"); label(cv,800,600,"銅鑼灣"); label(cv,-300,0,"維多利亞港");
        label(cv,0,1500,"香港島"); label(cv,0,-1550,"九龍半島");
        p.setShadowLayer(0,0,0,0);
        // shop blips (same coords as minimap)
        blip(cv,0,-860,Color.rgb(90,220,120),"$"); blip(cv,420,580,Color.rgb(240,90,90),"+");
        blip(cv,-560,-860,Color.rgb(100,170,255),"车"); blip(cv,120,-600,Color.rgb(150,180,255),"警");
        blip(cv,40,-600,Color.rgb(255,150,200),"衣"); blip(cv,-160,-620,Color.rgb(150,255,200),"安");
        blip(cv,-600,-860,Color.rgb(255,190,90),"库"); blip(cv,-80,-580,Color.rgb(240,120,120),"药");
        blip(cv,0,620,Color.rgb(120,230,160),"$");
        if(state!=null){
            if(state.optInt("markerOn",0)==1) blip(cv,(float)state.optDouble("markerX"),(float)state.optDouble("markerZ"),Color.rgb(255,210,60),"!");
            if(state.optInt("wpOn",0)==1){
                float x=sx((float)state.optDouble("wpX")), y=sy((float)state.optDouble("wpZ"));
                p.setColor(Color.rgb(80,220,255)); p.setStyle(Paint.Style.STROKE); p.setStrokeWidth(4);
                cv.drawCircle(x,y,16,p);
                cv.drawLine(x-22,y,x+22,y,p); cv.drawLine(x,y-22,x,y+22,p);
                p.setStyle(Paint.Style.FILL);
            }
            // player arrow
            float px=sx((float)state.optDouble("px")), py=sy((float)state.optDouble("pz"));
            float yaw=(float)state.optDouble("yaw",0);
            float ang=(float)Math.atan2(Math.sin(yaw),-Math.cos(yaw));
            Path path=new Path();
            path.moveTo(px+(float)Math.sin(ang)*18, py-(float)Math.cos(ang)*18);
            path.lineTo(px+(float)Math.sin(ang+2.5f)*13, py-(float)Math.cos(ang+2.5f)*13);
            path.lineTo(px+(float)Math.sin(ang-2.5f)*13, py-(float)Math.cos(ang-2.5f)*13);
            path.close(); p.setColor(Color.rgb(255,233,168)); cv.drawPath(path,p);
        }
        p.setColor(Color.WHITE); p.setTextSize(24); p.setTextAlign(Paint.Align.LEFT);
        cv.drawText("点任意位置设航点 · 青色光柱会出现在世界里", 18, 36, p);
    }
    private void road(Canvas cv,float wx,float wz,float ww,float wd){
        cv.drawRect(sx(wx-ww/2),sy(wz-wd/2),sx(wx+ww/2),sy(wz+wd/2),p);
    }
    private void label(Canvas cv,float wx,float wz,String s){ cv.drawText(s,sx(wx),sy(wz),p); }
    private void blip(Canvas cv,float wx,float wz,int color,String ch){
        float x=sx(wx), y=sy(wz);
        p.setStyle(Paint.Style.FILL); p.setColor(color); cv.drawCircle(x,y,15,p);
        p.setColor(Color.BLACK); p.setTextSize(20); p.setTextAlign(Paint.Align.CENTER);
        cv.drawText(ch,x,y+7,p); p.setTextAlign(Paint.Align.CENTER);
    }
    @Override public boolean onTouchEvent(MotionEvent e){
        if(e.getActionMasked()==MotionEvent.ACTION_DOWN&&listener!=null){
            listener.onWaypoint(wx(e.getX()),wz(e.getY()));
            invalidate();
            return true;
        }
        return true;
    }
}
