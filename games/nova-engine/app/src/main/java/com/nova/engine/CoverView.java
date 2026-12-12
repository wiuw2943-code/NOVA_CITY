package com.nova.engine;

import android.content.Context;
import android.graphics.Canvas;
import android.graphics.Color;
import android.graphics.LinearGradient;
import android.graphics.Paint;
import android.graphics.Path;
import android.graphics.Shader;
import android.view.View;

/** GTA-style cover artwork (0.6): sunset gradient sky, sun, layered skyline with lit
 *  windows, palm silhouettes, road + car silhouette. Drawn procedurally, no assets. */
public class CoverView extends View {
    private final Paint p = new Paint(Paint.ANTI_ALIAS_FLAG);
    public CoverView(Context c){ super(c); }

    @Override protected void onDraw(Canvas cv){
        super.onDraw(cv);
        int W=getWidth(), H=getHeight(); if(W<=0||H<=0) return;
        // sky sunset gradient
        p.setShader(new LinearGradient(0,0,0,H*0.85f,
            new int[]{Color.rgb(24,32,72),Color.rgb(96,52,96),Color.rgb(210,96,64),Color.rgb(248,168,84)},
            new float[]{0f,0.45f,0.75f,1f}, Shader.TileMode.CLAMP));
        cv.drawRect(0,0,W,H,p); p.setShader(null);
        // sun disc + glow
        float sx=W*0.72f, sy=H*0.52f;
        p.setColor(Color.argb(70,255,190,90)); cv.drawCircle(sx,sy,H*0.30f,p);
        p.setColor(Color.rgb(255,214,120)); cv.drawCircle(sx,sy,H*0.16f,p);
        // clouds
        p.setColor(Color.argb(60,255,220,200));
        for(int i=0;i<5;i++){ float cx=W*(0.12f+i*0.18f), cy=H*(0.12f+(i%3)*0.07f);
            cv.drawOval(cx-90,cy-14,cx+90,cy+14,p); cv.drawOval(cx-50,cy-22,cx+60,cy+16,p); }
        // far skyline
        drawSkyline(cv,W,H,0.62f,Color.rgb(52,44,74),7,0.5f);
        // near skyline with lit windows
        drawSkyline(cv,W,H,0.78f,Color.rgb(16,16,28),13,1.0f);
        // ground / road
        p.setColor(Color.rgb(12,12,20)); cv.drawRect(0,H*0.84f,W,H,p);
        p.setColor(Color.rgb(38,38,48));
        Path road=new Path(); road.moveTo(W*0.52f,H*0.84f); road.lineTo(W*0.68f,H*0.84f); road.lineTo(W*0.95f,H); road.lineTo(W*0.3f,H); road.close();
        cv.drawPath(road,p);
        p.setColor(Color.rgb(240,220,120));
        for(int i=0;i<4;i++){ float y=H*(0.87f+i*0.035f), w=4+i*5;
            cv.drawRect(W*0.615f-w/2,y,W*0.615f+w/2,y+8+i*3,p); }
        // car silhouette on road
        float cx=W*0.62f, cy=H*0.90f, cw=W*0.16f, ch=H*0.07f;
        p.setColor(Color.rgb(8,8,14));
        cv.drawRect(cx-cw/2,cy-ch*0.4f,cx+cw/2,cy+ch*0.4f,p);
        cv.drawRect(cx-cw*0.28f,cy-ch*0.95f,cx+cw*0.22f,cy-ch*0.35f,p);
        cv.drawCircle(cx-cw*0.3f,cy+ch*0.42f,ch*0.22f,p); cv.drawCircle(cx+cw*0.3f,cy+ch*0.42f,ch*0.22f,p);
        p.setColor(Color.rgb(255,240,180)); cv.drawCircle(cx+cw*0.46f,cy,ch*0.1f,p);
        // palms
        drawPalm(cv,W*0.08f,H*0.86f,H*0.34f); drawPalm(cv,W*0.92f,H*0.86f,H*0.28f); drawPalm(cv,W*0.86f,H*0.86f,H*0.2f);
    }
    private void drawSkyline(Canvas cv,int W,int H,float base,int color,int seed,float alpha){
        p.setColor(color); p.setAlpha((int)(255*alpha));
        int x=-10; java.util.Random r=new java.util.Random(seed*7919);
        float baseY=H*base;
        while(x<W+20){
            int bw=40+r.nextInt(70); int bh=(int)(H*(0.10f+r.nextFloat()*0.30f));
            cv.drawRect(x,baseY-bh,x+bw,baseY,p);
            if(r.nextFloat()<0.4f) cv.drawRect(x+bw/2-3,baseY-bh-16,x+bw/2+3,baseY-bh,p); // antenna
            // lit windows
            p.setColor(Color.argb((int)(200*alpha),255,214,120));
            for(int wy=(int)(baseY-bh+10); wy<baseY-8; wy+=16)
                for(int wx=x+6; wx<x+bw-8; wx+=14)
                    if(r.nextFloat()<0.35f) cv.drawRect(wx,wy,wx+6,wy+8,p);
            p.setColor(color); p.setAlpha((int)(255*alpha));
            x+=bw+6+r.nextInt(14);
        }
        p.setAlpha(255);
    }
    private void drawPalm(Canvas cv,float x,float baseY,float h){
        p.setColor(Color.rgb(10,14,12)); p.setStrokeWidth(7); p.setStyle(Paint.Style.STROKE);
        Path trunk=new Path(); trunk.moveTo(x,baseY); trunk.quadTo(x+10,baseY-h*0.55f,x+22,baseY-h);
        cv.drawPath(trunk,p);
        p.setStrokeWidth(5);
        for(int i=0;i<6;i++){ double a=Math.PI*(0.08+i*0.16);
            float ex=x+22+(float)Math.cos(a)*h*0.42f, ey=baseY-h-(float)Math.sin(a)*h*0.18f+h*0.1f;
            Path fr=new Path(); fr.moveTo(x+22,baseY-h); fr.quadTo(x+22+(ex-x-22)*0.5f,ey-h*0.12f,ex,ey);
            cv.drawPath(fr,p); }
        p.setStyle(Paint.Style.FILL);
    }
}
