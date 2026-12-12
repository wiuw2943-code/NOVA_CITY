package com.nova.engine;

import android.content.Context;
import android.graphics.Canvas;
import android.graphics.Color;
import android.graphics.Paint;
import android.view.MotionEvent;
import android.view.View;

/** 0.9.3 backpack character preview (Arena-Breakout-style left panel).
 *  Honest scope: this is a Canvas-drawn procedural character (the native 3D
 *  renderer is paused while the bag UI is open), showing equipped gear:
 *  cap/helmet, armor vest, backpack, current weapon. Drag to rotate
 *  (front/back views; backpack visible from behind). Slow auto-rotate. */
public class CharacterView extends View {
    public String weaponId="m4a1";
    public int armor=50;
    public boolean hasBackpack=true;
    private float angle=0.4f; // radians, 0 = facing viewer
    private float lastX=-1;
    private final Paint p=new Paint(Paint.ANTI_ALIAS_FLAG);
    public CharacterView(Context c){ super(c); }

    @Override public boolean onTouchEvent(MotionEvent e){
        if(e.getActionMasked()==MotionEvent.ACTION_DOWN){ lastX=e.getX(); return true; }
        if(e.getActionMasked()==MotionEvent.ACTION_MOVE&&lastX>=0){
            angle+=(e.getX()-lastX)*0.01f; lastX=e.getX(); invalidate(); return true;
        }
        if(e.getActionMasked()==MotionEvent.ACTION_UP) lastX=-1;
        return true;
    }

    @Override protected void onDraw(Canvas cv){
        super.onDraw(cv);
        int w=getWidth(), h=getHeight(); if(w==0) return;
        angle+=0.004f; // slow auto-rotate
        float cx=w/2f;
        float s=Math.min(w,h)/340f; // scale unit
        float cos=(float)Math.cos(angle), sin=(float)Math.sin(angle);
        boolean back=cos<0;
        float squash=Math.max(0.25f,Math.abs(cos)); // side view narrows
        // ground shadow
        p.setStyle(Paint.Style.FILL); p.setColor(Color.argb(80,0,0,0));
        cv.drawOval(cx-70*s,h-42*s,cx+70*s,h-18*s,p);
        float baseY=h-30*s; // feet
        // legs
        p.setColor(Color.rgb(40,44,58));
        cv.drawRect(cx-34*s*squash,baseY-110*s,cx-6*s*squash,baseY,p);
        cv.drawRect(cx+6*s*squash,baseY-110*s,cx+34*s*squash,baseY,p);
        // boots
        p.setColor(Color.rgb(25,25,28));
        cv.drawRect(cx-36*s*squash,baseY-14*s,cx-4*s*squash,baseY,p);
        cv.drawRect(cx+4*s*squash,baseY-14*s,cx+36*s*squash,baseY,p);
        // torso (outfit blue)
        p.setColor(Color.rgb(51,77,140));
        cv.drawRect(cx-52*s*squash,baseY-230*s,cx+52*s*squash,baseY-108*s,p);
        // backpack (behind torso when facing viewer: peeks at sides; full when back)
        if(hasBackpack){
            p.setColor(Color.rgb(56,61,77));
            float bw=back?46:58;
            cv.drawRect(cx-bw*s*squash,baseY-225*s,cx+bw*s*squash,baseY-120*s,p);
            p.setColor(Color.rgb(70,76,95));
            cv.drawRect(cx-bw*0.7f*s*squash,baseY-200*s,cx+bw*0.7f*s*squash,baseY-140*s,p);
            if(!back){ // redraw torso front over pack center
                p.setColor(Color.rgb(51,77,140));
                cv.drawRect(cx-52*s*squash,baseY-230*s,cx+52*s*squash,baseY-108*s,p);
            }
        }
        // armor vest (front) — darker plate + straps; intensity by armor value
        if(!back){
            int a=120+(int)(armor*1.2f);
            p.setColor(Color.rgb(52,58,66));
            cv.drawRect(cx-44*s*squash,baseY-222*s,cx+44*s*squash,baseY-140*s,p);
            p.setColor(Color.argb(Math.min(255,a),90,100,115));
            cv.drawRect(cx-36*s*squash,baseY-210*s,cx+36*s*squash,baseY-160*s,p);
            p.setColor(Color.rgb(35,38,44));
            cv.drawRect(cx-44*s*squash,baseY-170*s,cx+44*s*squash,baseY-162*s,p);
        }
        // arms
        p.setColor(Color.rgb(51,77,140));
        cv.drawRect(cx-74*s*squash,baseY-226*s,cx-52*s*squash,baseY-130*s,p);
        cv.drawRect(cx+52*s*squash,baseY-226*s,cx+74*s*squash,baseY-130*s,p);
        // hands (skin)
        p.setColor(Color.rgb(217,158,115));
        cv.drawRect(cx-74*s*squash,baseY-130*s,cx-52*s*squash,baseY-112*s,p);
        cv.drawRect(cx+52*s*squash,baseY-130*s,cx+74*s*squash,baseY-112*s,p);
        // head
        p.setColor(Color.rgb(217,158,115));
        cv.drawRect(cx-26*s*squash,baseY-286*s,cx+26*s*squash,baseY-232*s,p);
        // cap (helmet slot)
        p.setColor(Color.rgb(31,31,41));
        cv.drawRect(cx-30*s*squash,baseY-296*s,cx+30*s*squash,baseY-278*s,p);
        if(!back) cv.drawRect(cx-26*s*squash,baseY-282*s,cx+26*s*squash,baseY-274*s,p);
        // weapon in right hand (front/side) or slung on back
        p.setColor(Color.rgb(30,30,34));
        if(back){
            // slung diagonally on backpack
            cv.save(); cv.rotate(-28,cx,baseY-180*s);
            cv.drawRect(cx-8*s,baseY-250*s,cx+8*s,baseY-110*s,p);
            cv.restore();
        } else if(!"knife".equals(weaponId)){
            cv.save(); cv.rotate(18,cx+62*s*squash,baseY-120*s);
            cv.drawRect(cx+56*s*squash,baseY-240*s,cx+68*s*squash,baseY-100*s,p);
            cv.restore();
        } else {
            cv.drawRect(cx+56*s*squash,baseY-150*s,cx+66*s*squash,baseY-105*s,p);
        }
        // hint
        p.setColor(Color.argb(160,255,255,255)); p.setTextSize(20); p.setTextAlign(Paint.Align.CENTER);
        cv.drawText("拖动旋转",cx,26,p);
        postInvalidateDelayed(50);
    }
}
