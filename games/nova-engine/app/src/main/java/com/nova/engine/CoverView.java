package com.nova.engine;

import android.content.Context;
import android.graphics.Canvas;
import android.graphics.Color;
import android.graphics.LinearGradient;
import android.graphics.Paint;
import android.graphics.Path;
import android.graphics.RectF;
import android.graphics.Shader;
import android.graphics.Typeface;
import android.view.View;

/** Vice City STYLE cover artwork (0.8) - original procedural art homage:
 *  neon sunset gradient (purple->pink->orange->gold), scanline-cut sun, starfield,
 *  layered skyline with neon windows, palm silhouettes, sports-car silhouette with
 *  neon underglow, chrome-gradient "NOVA CITY" title. No Rockstar assets used. */
public class CoverView extends View {
    private final Paint p = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint tp = new Paint(Paint.ANTI_ALIAS_FLAG);
    public CoverView(Context c){ super(c); }

    @Override protected void onDraw(Canvas cv){
        super.onDraw(cv);
        int W=getWidth(), H=getHeight(); if(W<=0||H<=0) return;
        float horizon=H*0.80f;
        // neon sunset sky
        p.setShader(new LinearGradient(0,0,0,horizon,
            new int[]{Color.rgb(43,16,85),Color.rgb(120,30,110),Color.rgb(255,46,136),Color.rgb(255,110,64),Color.rgb(255,209,102)},
            new float[]{0f,0.38f,0.62f,0.84f,1f}, Shader.TileMode.CLAMP));
        cv.drawRect(0,0,W,H,p); p.setShader(null);
        // stars
        java.util.Random sr=new java.util.Random(7);
        p.setColor(Color.WHITE);
        for(int i=0;i<70;i++){ float x=sr.nextFloat()*W, y=sr.nextFloat()*H*0.35f;
            p.setAlpha(60+sr.nextInt(140)); cv.drawCircle(x,y,1.2f+sr.nextFloat()*1.6f,p); }
        p.setAlpha(255);
        // sun with scanline cuts (synthwave)
        float sx=W*0.66f, sy=H*0.58f, R=H*0.30f;
        p.setShader(new LinearGradient(0,sy-R,0,sy+R,
            new int[]{Color.rgb(255,230,140),Color.rgb(255,140,90),Color.rgb(255,46,136)},
            new float[]{0f,0.55f,1f}, Shader.TileMode.CLAMP));
        cv.drawCircle(sx,sy,R,p); p.setShader(null);
        // glow ring
        p.setStyle(Paint.Style.STROKE); p.setStrokeWidth(10); p.setColor(Color.argb(50,255,120,160));
        cv.drawCircle(sx,sy,R*1.08f,p); p.setStyle(Paint.Style.FILL);
        // scanline cuts in lower half (paint sky-colored bars over sun)
        float gap=2f, yy=sy+R*0.05f;
        while(yy<sy+R){
            float t=(yy)/horizon; t=Math.max(0f,Math.min(1f,t));
            int col = t<0.62f? Color.rgb(255,46,136) : (t<0.84f? Color.rgb(255,110,64):Color.rgb(255,209,102));
            p.setColor(col);
            float half=(float)Math.sqrt(Math.max(0,R*R-(yy-sy)*(yy-sy)));
            cv.drawRect(sx-half,yy,sx+half,yy+gap,p);
            yy+=gap+H*0.018f; gap+=1.6f;
        }
        // ground
        p.setColor(Color.rgb(16,10,34)); cv.drawRect(0,horizon,W,H,p);
        // neon reflection streaks
        java.util.Random rr=new java.util.Random(3);
        for(int i=0;i<34;i++){
            float y2=horizon+6+i*(H-horizon-12)/34f;
            float ln=W*(0.04f+rr.nextFloat()*0.22f), x=rr.nextFloat()*(W-ln);
            int col=rr.nextInt(3)==0?Icons.PINK:(rr.nextInt(2)==0?Icons.CYAN:Icons.ORANGE);
            p.setColor(col); p.setAlpha(90); cv.drawRect(x,y2,x+ln,y2+2.5f,p);
        }
        p.setAlpha(255);
        // skyline layers
        drawSkyline(cv,W,H,horizon,Color.rgb(38,20,70),11,false);
        drawSkyline(cv,W,H,horizon,Color.rgb(12,8,26),23,true);
        // palms
        drawPalm(cv,W*0.06f,H*0.97f,H*0.46f,1);
        drawPalm(cv,W*0.94f,H*0.97f,H*0.40f,-1);
        drawPalm(cv,W*0.86f,H*0.97f,H*0.28f,-1);
        // sports car silhouette + underglow
        drawCar(cv,W*0.68f,H*0.94f,W*0.34f);
        // chrome title (top-left, above menu)
        drawTitle(cv, W*0.035f, H*0.05f, H*0.115f);
    }

    private void drawTitle(Canvas cv, float x, float y, float size){
        tp.setTypeface(Typeface.create(Typeface.DEFAULT_BOLD, Typeface.BOLD_ITALIC));
        tp.setTextSize(size);
        String[] lines={"NOVA","CITY"};
        for(int i=0;i<lines.length;i++){
            String t=lines[i];
            float ty=y+size*(i+1)*1.02f;
            float tw=tp.measureText(t);
            // neon glow (pink, blurred via shadow)
            tp.setShader(null); tp.setColor(Icons.PINK);
            tp.setShadowLayer(size*0.28f,0,0,Icons.PINK);
            tp.setStyle(Paint.Style.STROKE); tp.setStrokeWidth(size*0.10f);
            cv.drawText(t,x,ty,tp);
            // navy outline
            tp.setShadowLayer(0,0,0,0); tp.setColor(Color.rgb(10,10,40));
            tp.setStrokeWidth(size*0.13f);
            cv.drawText(t,x,ty,tp);
            // chrome gradient fill
            tp.setStyle(Paint.Style.FILL);
            tp.setShader(new LinearGradient(0,ty-size,0,ty,
                new int[]{Color.WHITE,Color.rgb(170,240,255),Color.rgb(40,120,255),Icons.PINK,Color.rgb(255,220,150)},
                new float[]{0f,0.38f,0.54f,0.68f,1f}, Shader.TileMode.CLAMP));
            cv.drawText(t,x,ty,tp);
            tp.setShader(null);
            // cyan underline swoosh on second line
            if(i==1){
                p.setColor(Icons.CYAN); p.setStyle(Paint.Style.STROKE); p.setStrokeWidth(size*0.06f);
                Path sw=new Path(); sw.moveTo(x,ty+size*0.16f);
                sw.quadTo(x+tw*0.5f,ty+size*0.30f,x+tw*1.04f,ty+size*0.10f);
                cv.drawPath(sw,p); p.setStyle(Paint.Style.FILL);
            }
        }
    }

    private void drawCar(Canvas cv, float cx, float cy, float w){
        float h=w*0.30f;
        // underglow
        p.setColor(Color.argb(120,255,46,136));
        cv.drawOval(new RectF(cx-w*0.55f,cy-h*0.12f,cx+w*0.55f,cy+h*0.18f),p);
        p.setColor(Color.rgb(10,8,22));
        Path body=new Path();
        body.moveTo(cx-w*0.50f,cy-h*0.28f); body.lineTo(cx-w*0.47f,cy-h*0.52f);
        body.lineTo(cx-w*0.30f,cy-h*0.60f); body.lineTo(cx-w*0.16f,cy-h*0.92f);
        body.lineTo(cx+w*0.10f,cy-h*0.98f); body.lineTo(cx+w*0.24f,cy-h*0.62f);
        body.lineTo(cx+w*0.42f,cy-h*0.55f); body.lineTo(cx+w*0.50f,cy-h*0.40f);
        body.lineTo(cx+w*0.50f,cy-h*0.26f); body.lineTo(cx+w*0.34f,cy-h*0.24f);
        body.lineTo(cx+w*0.30f,cy-h*0.06f); body.lineTo(cx+w*0.16f,cy-h*0.06f);
        body.lineTo(cx+w*0.12f,cy-h*0.24f); body.lineTo(cx-w*0.18f,cy-h*0.24f);
        body.lineTo(cx-w*0.22f,cy-h*0.06f); body.lineTo(cx-w*0.36f,cy-h*0.06f);
        body.lineTo(cx-w*0.40f,cy-h*0.24f); body.close();
        cv.drawPath(body,p);
        // cabin glass
        p.setColor(Color.argb(190,0,150,190));
        Path glass=new Path();
        glass.moveTo(cx-w*0.11f,cy-h*0.84f); glass.lineTo(cx+w*0.06f,cy-h*0.87f);
        glass.lineTo(cx+w*0.16f,cy-h*0.65f); glass.lineTo(cx-w*0.02f,cy-h*0.64f); glass.close();
        cv.drawPath(glass,p);
        // neon side stripe
        p.setStyle(Paint.Style.STROKE); p.setStrokeWidth(Math.max(2,w*0.012f)); p.setColor(Icons.CYAN);
        cv.drawLine(cx-w*0.46f,cy-h*0.36f,cx+w*0.46f,cy-h*0.36f,p);
        // spoiler
        p.setStyle(Paint.Style.FILL); p.setColor(Color.rgb(10,8,22));
        Path sp=new Path(); sp.moveTo(cx-w*0.52f,cy-h*0.72f); sp.lineTo(cx-w*0.38f,cy-h*0.72f);
        sp.lineTo(cx-w*0.40f,cy-h*0.60f); sp.lineTo(cx-w*0.50f,cy-h*0.60f); sp.close(); cv.drawPath(sp,p);
        // wheels + neon rims
        for(float wx:new float[]{cx-w*0.29f,cx+w*0.23f}){
            float r=h*0.20f;
            p.setColor(Color.rgb(5,4,12)); cv.drawCircle(wx,cy-r*0.95f,r,p);
            p.setStyle(Paint.Style.STROKE); p.setStrokeWidth(Math.max(2,w*0.01f)); p.setColor(Icons.PINK);
            cv.drawCircle(wx,cy-r*0.95f,r*0.55f,p); p.setStyle(Paint.Style.FILL);
        }
        // lights
        p.setColor(Color.rgb(255,240,180)); cv.drawOval(new RectF(cx+w*0.44f,cy-h*0.48f,cx+w*0.50f,cy-h*0.40f),p);
        p.setColor(Color.rgb(255,60,60)); cv.drawRect(cx-w*0.50f,cy-h*0.46f,cx-w*0.44f,cy-h*0.40f,p);
    }

    private void drawSkyline(Canvas cv,int W,int H,float horizon,int color,int seed,boolean windows){
        p.setColor(color);
        java.util.Random r=new java.util.Random(seed*7919L);
        int x=-10;
        while(x<W+20){
            int bw=(int)(W*(0.04f+r.nextFloat()*0.07f));
            int bh=(int)(horizon*(0.18f+r.nextFloat()*0.34f));
            cv.drawRect(x,horizon-bh,x+bw,horizon,p);
            if(r.nextFloat()<0.35f) cv.drawRect(x+bw/2-2,horizon-bh-14,x+bw/2+2,horizon-bh,p);
            if(windows){
                for(int wy=(int)(horizon-bh+8); wy<horizon-10; wy+=18)
                    for(int wx=x+6; wx<x+bw-8; wx+=15)
                        if(r.nextFloat()<0.4f){
                            int wc=r.nextInt(3)==0?Icons.CYAN:(r.nextInt(2)==0?Icons.PINK:Color.rgb(255,220,120));
                            p.setColor(wc); p.setAlpha(220); cv.drawRect(wx,wy,wx+7,wy+10,p); p.setAlpha(255);
                        }
                p.setColor(color);
            }
            x+=bw+4+r.nextInt(12);
        }
    }

    private void drawPalm(Canvas cv,float x,float baseY,float h,int lean){
        p.setColor(Color.rgb(8,6,16)); p.setStrokeWidth(Math.max(3,h*0.03f)); p.setStyle(Paint.Style.STROKE);
        p.setStrokeCap(Paint.Cap.ROUND);
        float topX=x+lean*h*0.16f, topY=baseY-h;
        Path trunk=new Path(); trunk.moveTo(x,baseY);
        trunk.quadTo(x+lean*h*0.02f,baseY-h*0.55f,topX,topY);
        cv.drawPath(trunk,p);
        p.setStrokeWidth(Math.max(2,h*0.016f));
        for(int i=0;i<7;i++){
            double a=Math.toRadians(-170+i*28);
            float L=h*0.5f;
            float ex=topX+(float)Math.cos(a)*L, ey=topY+(float)Math.sin(a)*L*0.55f+h*0.12f;
            float mx=topX+(float)Math.cos(a)*L*0.55f, my=topY+(float)Math.sin(a)*L*0.55f-h*0.14f;
            Path fr=new Path(); fr.moveTo(topX,topY); fr.quadTo(mx,my,ex,ey);
            cv.drawPath(fr,p);
        }
        p.setStyle(Paint.Style.FILL);
        cv.drawCircle(topX,topY+4,h*0.03f,p);
    }
}
