package com.extraction.game.engine;

import android.graphics.Bitmap;
import android.graphics.Canvas;
import android.graphics.Color;
import android.graphics.Paint;
import android.graphics.RectF;
import android.opengl.GLES20;
import android.opengl.GLUtils;
import java.util.Random;

/** Procedural textures generated in code (no image assets). "Realistic-styled":
 *  noise, weathering stains, cracks, brick courses, wood grain, rust. */
public class TextureGen {
    public static final int GRASS=0, ASPHALT=1, BRICK=2, CONCRETE=3, WOOD=4, METAL=5, ROOF=6, DIRT=7, WHITE=8, GLASS=9, SIDEWALK=10;
    public static final int COUNT=11;
    private final int[] texIds=new int[COUNT];

    public void uploadAll(){
        for(int i=0;i<COUNT;i++){
            Bitmap b=make(i);
            int[] id=new int[1]; GLES20.glGenTextures(1,id,0);
            GLES20.glBindTexture(GLES20.GL_TEXTURE_2D,id[0]);
            GLES20.glTexParameteri(GLES20.GL_TEXTURE_2D,GLES20.GL_TEXTURE_WRAP_S,GLES20.GL_REPEAT);
            GLES20.glTexParameteri(GLES20.GL_TEXTURE_2D,GLES20.GL_TEXTURE_WRAP_T,GLES20.GL_REPEAT);
            GLES20.glTexParameteri(GLES20.GL_TEXTURE_2D,GLES20.GL_TEXTURE_MIN_FILTER,GLES20.GL_LINEAR_MIPMAP_LINEAR);
            GLES20.glTexParameteri(GLES20.GL_TEXTURE_2D,GLES20.GL_TEXTURE_MAG_FILTER,GLES20.GL_LINEAR);
            GLUtils.texImage2D(GLES20.GL_TEXTURE_2D,0,b,0);
            GLES20.glGenerateMipmap(GLES20.GL_TEXTURE_2D);
            b.recycle();
            texIds[i]=id[0];
        }
    }
    public int get(int i){ return texIds[i]; }

    private Bitmap make(int kind){
        int S=256;
        Bitmap b=Bitmap.createBitmap(S,S,Bitmap.Config.ARGB_8888);
        Canvas c=new Canvas(b); Paint p=new Paint(); Random rnd=new Random(kind*7919+13);
        switch(kind){
            case GRASS: {
                c.drawColor(Color.rgb(88,116,58));
                for(int i=0;i<2600;i++){ p.setColor(Color.rgb(70+rnd.nextInt(50),105+rnd.nextInt(55),45+rnd.nextInt(35)));
                    float x=rnd.nextFloat()*S,y=rnd.nextFloat()*S; c.drawLine(x,y,x+2,y-4-rnd.nextInt(5),p); }
                for(int i=0;i<50;i++){ p.setColor(Color.argb(40,60,70,40)); c.drawCircle(rnd.nextFloat()*S,rnd.nextFloat()*S,6+rnd.nextInt(18),p); }
                break; }
            case ASPHALT: {
                c.drawColor(Color.rgb(56,58,62));
                for(int i=0;i<2200;i++){ int g=45+rnd.nextInt(45); p.setColor(Color.rgb(g,g,g+3));
                    c.drawRect(rnd.nextFloat()*S,rnd.nextFloat()*S,2,2,p); }
                p.setColor(Color.argb(90,25,25,28)); p.setStrokeWidth(2);
                for(int i=0;i<7;i++){ float x=rnd.nextFloat()*S,y=rnd.nextFloat()*S;
                    c.drawLine(x,y,x+30-rnd.nextInt(60),y+40-rnd.nextInt(80),p); c.drawLine(x,y,x-20+rnd.nextInt(40),y+30,p); } // cracks
                for(int i=0;i<24;i++){ p.setColor(Color.argb(35,20,20,20)); c.drawCircle(rnd.nextFloat()*S,rnd.nextFloat()*S,8+rnd.nextInt(22),p); } // oil stains
                break; }
            case BRICK: {
                c.drawColor(Color.rgb(140,92,72));
                int bh=21,bw=52;
                for(int y=0;y<S;y+=bh){ int off=((y/bh)%2)*bw/2;
                    for(int x=-bw;x<S+bw;x+=bw){ int r=135+rnd.nextInt(35),g=85+rnd.nextInt(25),bl=62+rnd.nextInt(20);
                        p.setColor(Color.rgb(r,g,bl)); c.drawRect(x+off+2,y+2,x+off+bw-2,y+bh-2,p); } }
                for(int i=0;i<300;i++){ p.setColor(Color.argb(30,60,40,30)); c.drawRect(rnd.nextFloat()*S,rnd.nextFloat()*S,3,3,p); }
                for(int i=0;i<12;i++){ p.setColor(Color.argb(28,40,40,40)); float x=rnd.nextFloat()*S; c.drawRect(x,rnd.nextFloat()*S*0.5f,5+rnd.nextInt(10),60+rnd.nextInt(120),p); } // weathering streaks
                break; }
            case CONCRETE: {
                c.drawColor(Color.rgb(162,158,148));
                for(int i=0;i<1600;i++){ int g=140+rnd.nextInt(45); p.setColor(Color.rgb(g,g-2,g-10)); c.drawRect(rnd.nextFloat()*S,rnd.nextFloat()*S,3,3,p); }
                p.setColor(Color.argb(70,100,98,90)); p.setStrokeWidth(2); c.drawRect(3,3,S-3,S-3,p);
                for(int i=0;i<10;i++){ p.setColor(Color.argb(26,70,70,66)); float x=rnd.nextFloat()*S; c.drawRect(x,0,4+rnd.nextInt(8),40+rnd.nextInt(140),p); }
                break; }
            case WOOD: {
                c.drawColor(Color.rgb(132,100,64));
                for(int y=0;y<S;y+=42){ p.setColor(Color.rgb(118+rnd.nextInt(24),88+rnd.nextInt(18),54+rnd.nextInt(14))); c.drawRect(0,y,S,y+40,p);
                    p.setColor(Color.rgb(84,62,38)); c.drawRect(0,y+40,S,y+42,p); }
                p.setColor(Color.argb(80,90,66,40)); p.setStrokeWidth(1);
                for(int i=0;i<46;i++){ float y=rnd.nextFloat()*S; c.drawLine(0,y,S,y+(rnd.nextFloat()*8-4),p); }
                break; }
            case METAL: { // corrugated
                for(int x=0;x<S;x+=24){ p.setColor(Color.rgb(128,142,152)); c.drawRect(x,0,x+12,S,p);
                    p.setColor(Color.rgb(96,110,120)); c.drawRect(x+12,0,x+24,S,p); }
                for(int i=0;i<26;i++){ p.setColor(Color.argb(50,138,96,58)); c.drawCircle(rnd.nextFloat()*S,rnd.nextFloat()*S,4+rnd.nextInt(16),p); } // rust
                break; }
            case ROOF: {
                c.drawColor(Color.rgb(116,70,56));
                for(int y=0;y<S;y+=26){ int off=((y/26)%2)*20;
                    for(int x=-40;x<S+40;x+=40){ p.setColor(Color.rgb(108+rnd.nextInt(26),64+rnd.nextInt(16),50+rnd.nextInt(12)));
                        c.drawRect(x+off+2,y+2,x+off+38,y+24,p); } }
                break; }
            case DIRT: {
                c.drawColor(Color.rgb(118,96,70));
                for(int i=0;i<2000;i++){ int r=100+rnd.nextInt(50); p.setColor(Color.rgb(r,r-22,r-48)); c.drawRect(rnd.nextFloat()*S,rnd.nextFloat()*S,3,3,p); }
                for(int i=0;i<40;i++){ p.setColor(Color.rgb(150,142,128)); c.drawCircle(rnd.nextFloat()*S,rnd.nextFloat()*S,2+rnd.nextInt(4),p); }
                break; }
            case WHITE: {
                c.drawColor(Color.rgb(238,238,232));
                for(int i=0;i<500;i++){ int g=220+rnd.nextInt(25); p.setColor(Color.rgb(g,g,g-4)); c.drawRect(rnd.nextFloat()*S,rnd.nextFloat()*S,3,3,p); }
                break; }
            case GLASS: {
                c.drawColor(Color.rgb(120,170,200));
                p.setColor(Color.argb(120,220,240,255));
                c.drawRect(new RectF(20,0,90,S),p); c.drawRect(new RectF(140,0,175,S),p); // reflection streaks
                p.setColor(Color.argb(60,40,70,100)); c.drawRect(new RectF(0,180,S,S),p);
                break; }
            case SIDEWALK: {
                c.drawColor(Color.rgb(172,170,162));
                for(int i=0;i<1200;i++){ int g=150+rnd.nextInt(40); p.setColor(Color.rgb(g,g,g-4)); c.drawRect(rnd.nextFloat()*S,rnd.nextFloat()*S,3,3,p); }
                p.setColor(Color.rgb(120,118,110)); p.setStrokeWidth(3);
                c.drawLine(0,0,S,0,p); c.drawLine(0,0,0,S,p); c.drawLine(S/2,0,S/2,S,p); c.drawLine(0,S/2,S,S/2,p);
                break; }
        }
        return b;
    }
}
