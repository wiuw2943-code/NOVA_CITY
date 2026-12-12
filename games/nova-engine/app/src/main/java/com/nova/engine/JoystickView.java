package com.nova.engine;

import android.content.Context;
import android.graphics.Canvas;
import android.graphics.Color;
import android.graphics.Paint;
import android.view.MotionEvent;
import android.view.View;

/** Touch joystick. Output: dx -1..1 (right+), dy -1..1 (down+; push up = dy<0 = forward).
 *
 *  0.9.3 multi-touch fix: track OUR pointer by ID. The old version used
 *  e.getX() (pointer index 0) and returned true for every action, so when the
 *  joystick finger went down FIRST, a second finger (look drag) could be
 *  swallowed by this view and the camera never moved (user repro: joystick
 *  first = look dead; look first = both work). Now: only the first pointer
 *  that lands on the joystick drives it; other pointers are NOT consumed
 *  (return false) so look/buttons still receive them. Look-drag itself is
 *  handled at Activity level (dispatchTouchEvent) so it works in both orders. */
public class JoystickView extends View {
    public float dx=0, dy=0;
    public float sens=1.0f, deadzone=0.08f;
    private float knobX=0.5f, knobY=0.5f;
    private int joyId=-1;
    private final Paint p=new Paint(Paint.ANTI_ALIAS_FLAG);
    public JoystickView(Context c){ super(c); }
    @Override protected void onDraw(Canvas cv){
        super.onDraw(cv);
        float cx=getWidth()/2f, cy=getHeight()/2f, R=Math.min(getWidth(),getHeight())/2f-4;
        p.setStyle(Paint.Style.FILL); p.setColor(Color.argb(70,255,255,255)); cv.drawCircle(cx,cy,R,p);
        p.setStyle(Paint.Style.STROKE); p.setStrokeWidth(3); p.setColor(Color.argb(180,255,255,255)); cv.drawCircle(cx,cy,R,p);
        p.setStyle(Paint.Style.FILL); p.setColor(Color.argb(150,255,255,255));
        cv.drawCircle(knobX*getWidth(),knobY*getHeight(),R*0.42f,p);
    }
    @Override public boolean onTouchEvent(MotionEvent e){
        float cx=getWidth()/2f, cy=getHeight()/2f, R=Math.min(getWidth(),getHeight())/2f;
        int act=e.getActionMasked();
        if(act==MotionEvent.ACTION_DOWN){
            joyId=e.getPointerId(0);
            update(e,0,cx,cy,R);
            return true;
        }
        if(act==MotionEvent.ACTION_POINTER_DOWN){
            // A second finger landed on the joystick: do NOT consume it.
            // It belongs to look/buttons (handled at Activity level).
            return false;
        }
        if(act==MotionEvent.ACTION_MOVE){
            if(joyId<0) return false;
            int i=e.findPointerIndex(joyId);
            if(i<0) return false;
            update(e,i,cx,cy,R);
            return true;
        }
        if(act==MotionEvent.ACTION_POINTER_UP){
            int i=e.getActionIndex();
            if(e.getPointerId(i)==joyId){ joyId=-1; dx=0; dy=0; knobX=0.5f; knobY=0.5f; invalidate(); }
            return false;
        }
        if(act==MotionEvent.ACTION_UP||act==MotionEvent.ACTION_CANCEL){
            joyId=-1; dx=0; dy=0; knobX=0.5f; knobY=0.5f; invalidate();
            return true;
        }
        return false;
    }
    private void update(MotionEvent e,int i,float cx,float cy,float R){
        float ddx=(e.getX(i)-cx)/R, ddy=(e.getY(i)-cy)/R;
        float l=(float)Math.hypot(ddx,ddy); if(l>1){ ddx/=l; ddy/=l; }
        if(Math.hypot(ddx,ddy)<deadzone){ ddx=0; ddy=0; }
        else { ddx*=sens; ddy*=sens; float ll=(float)Math.hypot(ddx,ddy); if(ll>1){ ddx/=ll; ddy/=ll; } }
        dx=ddx; dy=ddy; knobX=0.5f+ddx*0.32f; knobY=0.5f+ddy*0.32f; invalidate();
    }
}
