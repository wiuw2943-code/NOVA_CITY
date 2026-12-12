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
    static final float X0=-1500, X1=1500, Z0=-1650, Z1=1750;
    public MapView(Context c){ super(c); }

    private float sx(float wx){ return (wx-X0)/(X1-X0)*getWidth(); }
    private float sy(float wz){ return (wz-Z0)/(Z1-Z0)*getHeight(); }
    private float wx(float px){ return X0 + px/getWidth()*(X1-X0); }
    private float wz(float py){ return Z0 + py/getHeight()*(Z1-Z0); }

    // 0.9.4: hand-authored simplified HK coastline (from public map knowledge,
    // original polygon, not copied tiles). World layout stays rectangular in
    // the engine (harbour band z -500..500); the map draws the recognisable
    // HK shape aligned to district positions: TST tip at (0,-520) narrowing
    // the harbour opposite Central, island long E-W with curved south coast.
    private Path poly(float[][] pts){
        Path pa=new Path();
        pa.moveTo(sx(pts[0][0]),sy(pts[0][1]));
        for(int i=1;i<pts.length;i++) pa.lineTo(sx(pts[i][0]),sy(pts[i][1]));
        pa.close(); return pa;
    }
    @Override protected void onDraw(Canvas cv){
        super.onDraw(cv);
        int w=getWidth(), h=getHeight(); if(w==0) return;
        // water everywhere first
        p.setStyle(Paint.Style.FILL); p.setColor(Color.rgb(28,78,138)); cv.drawRect(0,0,w,h,p);
        // Kowloon Peninsula: TST tip pointing south at x~0, harbour narrows there
        float[][] kowloon={{-1500,-1650},{1500,-1650},{1500,-760},{1050,-640},{700,-560},{420,-515},{180,-500},{60,-492},{0,-488},{-60,-492},{-180,-500},{-420,-515},{-700,-560},{-1050,-640},{-1500,-760}};
        p.setColor(Color.rgb(52,64,54)); cv.drawPath(poly(kowloon),p);
        // Hong Kong Island: long E-W, curved south coast, Peak inland
        float[][] island={{-1500,760},{-1050,640},{-700,560},{-420,515},{-180,500},{-60,492},{0,488},{60,492},{180,500},{420,515},{700,560},{1050,640},{1500,760},{1500,1080},{1150,1330},{800,1520},{420,1640},{60,1700},{-350,1660},{-750,1560},{-1120,1400},{-1380,1180},{-1500,1080}};
        p.setColor(Color.rgb(52,64,54)); cv.drawPath(poly(island),p);
        // hills (green): The Peak + Lion Rock + island south ridge
        p.setColor(Color.rgb(46,92,52));
        cv.drawCircle(sx(150),sy(1020),sx(150)-sx(-150),p);
        cv.drawCircle(sx(500),sy(-1350),sx(500)-sx(280),p);
        cv.drawCircle(sx(-650),sy(1180),sx(-650)-sx(-880),p);
        // urban grey blocks at built districts
        p.setColor(Color.rgb(96,100,104));
        urban(cv,0,-640,420,240); urban(cv,0,-860,520,240); urban(cv,-600,-860,420,240);
        urban(cv,0,600,560,220); urban(cv,430,600,380,200); urban(cv,820,610,420,220);
        urban(cv,-900,-700,500,300); urban(cv,900,-700,500,300);
        // roads: Nathan Road (N-S Kowloon), island north-shore road (E-W), cross-harbour bridge
        p.setColor(Color.rgb(150,155,160));
        road(cv,0,-1000,14,1000);           // Nathan Road axis
        road(cv,0,545,2800,12);             // island north shore
        road(cv,0,-545,2800,12);            // Kowloon waterfront road
        road(cv,0,-850,2800,10); road(cv,0,850,2800,10);
        road(cv,-400,-1050,10,1100); road(cv,400,-1050,10,1100);
        road(cv,0,1050,2800,10); road(cv,0,-1250,2800,10);
        p.setColor(Color.rgb(210,210,210)); cv.drawRect(sx(-7),sy(-500),sx(7),sy(500),p); // bridge
        // district labels (Simplified Chinese for UI readability; in-world signs stay Traditional)
        p.setColor(Color.WHITE); p.setTextSize(26); p.setTextAlign(Paint.Align.CENTER);
        p.setShadowLayer(4,0,2,Color.BLACK);
        label(cv,0,-620,"尖沙咀"); label(cv,0,620,"中环"); label(cv,430,600,"湾仔");
        label(cv,0,-870,"旺角"); label(cv,-610,-870,"深水埗"); label(cv,150,1000,"山顶");
        label(cv,500,-1350,"狮子山"); label(cv,800,600,"铜锣湾"); label(cv,-300,0,"维多利亚港");
        label(cv,0,1500,"香港岛"); label(cv,0,-1550,"九龙半岛");
        p.setShadowLayer(0,0,0,0);
        // shop blips (same coords as minimap)
        blip(cv,0,-860,Color.rgb(90,220,120),"$"); blip(cv,420,580,Color.rgb(240,90,90),"+");
        blip(cv,-560,-860,Color.rgb(100,170,255),"车"); blip(cv,120,-600,Color.rgb(150,180,255),"警");
        blip(cv,40,-600,Color.rgb(255,150,200),"衣"); blip(cv,-160,-620,Color.rgb(150,255,200),"安");
        blip(cv,-600,-860,Color.rgb(255,190,90),"库"); blip(cv,-80,-580,Color.rgb(240,120,120),"药");
        blip(cv,0,620,Color.rgb(120,230,160),"$");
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
            if(wpSet && Math.hypot(wxx-wpWX,wzz-wpWZ)<80){ wpSet=false; listener.onWaypoint(Float.NaN,Float.NaN); }
            else { wpSet=true; wpWX=wxx; wpWZ=wzz; listener.onWaypoint(wxx,wzz); }
            invalidate();
            return true;
        }
        return true;
    }
}
