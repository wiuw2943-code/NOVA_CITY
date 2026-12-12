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
    // 0.9.4: local pin drawn IMMEDIATELY on tap. 0.9.3 drew the pin only from
    // the state snapshot taken when the map opened (mapView.state=lastState),
    // so after tapping, the redraw still used wpOn=0 from the old snapshot and
    // no pin ever appeared on the big map (device report).
    public boolean wpSet=false; public float wpWX=0, wpWZ=0;
    private final Paint p = new Paint(Paint.ANTI_ALIAS_FLAG);
    static final float X0=-70, X1=70, Z0=-60, Z1=60; // 0.9.8 arena extents
    public MapView(Context c){ super(c); }

    private float sx(float wx){ return (wx-X0)/(X1-X0)*getWidth(); }
    private float sy(float wz){ return (wz-Z0)/(Z1-Z0)*getHeight(); }
    private float wx(float px){ return X0 + px/getWidth()*(X1-X0); }
    private float wz(float py){ return Z0 + py/getHeight()*(Z1-Z0); }

    // 0.9.8: arena map "中央对掏场" (120x110m). The Hong Kong big-map
    // drawing is retired with the arena default; world code stays in source.
    @Override protected void onDraw(Canvas cv){
        super.onDraw(cv);
        int w=getWidth(), h=getHeight(); if(w==0) return;
        p.setStyle(Paint.Style.FILL); p.setColor(Color.rgb(46,84,40)); cv.drawRect(0,0,w,h,p); // grass
        p.setColor(Color.rgb(120,96,64)); road(cv,0,0,24,116);                                 // dirt lane
        p.setColor(Color.rgb(150,150,148)); road(cv,0,-42,44,24); road(cv,0,42,44,24);         // base pads
        p.setColor(Color.rgb(190,190,186));                                                    // perimeter
        road(cv,-60,0,1,112); road(cv,60,0,1,112); road(cv,0,-55,121,1); road(cv,0,55,121,1);
        p.setColor(Color.rgb(120,110,96)); urban(cv,0,0,19,15);                                // central building
        p.setColor(Color.rgb(200,190,170));
        urban(cv,-14,-44,8,7); urban(cv,14,-44,8,7); urban(cv,-14,44,8,7); urban(cv,14,44,8,7); // simple houses
        p.setColor(Color.WHITE); p.setTextSize(28); p.setTextAlign(Paint.Align.CENTER);
        p.setShadowLayer(4,0,2,Color.BLACK);
        label(cv,0,-34,"A队基地"); label(cv,0,34,"B队基地"); label(cv,0,0,"中央楼");
        p.setTextSize(34); label(cv,0,-50,"中央对掏场");
        p.setShadowLayer(0,0,0,0);
        blip(cv,0,-48,Color.rgb(90,220,120),"$"); // supply point
        if(state!=null){
            if(state.optInt("markerOn",0)==1) blip(cv,(float)state.optDouble("markerX"),(float)state.optDouble("markerZ"),Color.rgb(255,210,60),"!");
            // waypoint pin: local tap pin takes priority, else restored state
            boolean hasWp = wpSet || state.optInt("wpOn",0)==1;
            float wpX = wpSet?wpWX:(float)state.optDouble("wpX");
            float wpZ = wpSet?wpWZ:(float)state.optDouble("wpZ");
            if(hasWp){
                float x=sx(wpX), y=sy(wpZ);
                // route line player -> waypoint (straight-line guide)
                float px0=sx((float)state.optDouble("px")), py0=sy((float)state.optDouble("pz"));
                p.setColor(Color.argb(170,80,220,255)); p.setStyle(Paint.Style.STROKE); p.setStrokeWidth(4);
                cv.drawLine(px0,py0,x,y,p);
                // pin: filled dot + ring + label (always visible, no popup)
                p.setStyle(Paint.Style.FILL); p.setColor(Color.rgb(80,220,255));
                cv.drawCircle(x,y,11,p);
                p.setStyle(Paint.Style.STROKE); p.setStrokeWidth(4);
                cv.drawCircle(x,y,19,p);
                cv.drawLine(x-26,y,x+26,y,p); cv.drawLine(x,y-26,x,y+26,p);
                p.setStyle(Paint.Style.FILL); p.setColor(Color.WHITE); p.setTextSize(22);
                p.setShadowLayer(4,0,2,Color.BLACK);
                cv.drawText("航点",x,y-30,p);
                p.setShadowLayer(0,0,0,0);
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
    private void urban(Canvas cv,float wx,float wz,float ww,float wd){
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
            float wxx=wx(e.getX()), wzz=wz(e.getY());
            // tap near the existing pin clears it (handled by listener via sentinel)
            if(wpSet && Math.hypot(wxx-wpWX,wzz-wpWZ)<6){ wpSet=false; listener.onWaypoint(Float.NaN,Float.NaN); } // 0.9.8 arena scale
            else { wpSet=true; wpWX=wxx; wpWZ=wzz; listener.onWaypoint(wxx,wzz); }
            invalidate();
            return true;
        }
        return true;
    }
}
