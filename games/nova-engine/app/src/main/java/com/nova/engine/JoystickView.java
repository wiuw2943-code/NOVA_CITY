package com.nova.engine;

import android.content.Context;
import android.graphics.Canvas;
import android.graphics.Color;
import android.graphics.Paint;
import android.view.MotionEvent;
import android.view.View;

/** Touch joystick. Output: dx -1..1 (right+), dy -1..1 (down+; push up = dy<0 = forward). */
public class JoystickView extends View {
    public float dx=0, dy=0;
    public float sens=1.0f, deadzone=0.08f;
    private float knobX=0.5f, knobY=0.5f;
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
        switch(e.getActionMasked()){
            case MotionEvent.ACTION_DOWN: case MotionEvent.ACTION_MOVE: {
                float ddx=(e.getX()-cx)/R, ddy=(e.getY()-cy)/R;
                float l=(float)Math.hypot(ddx,ddy); if(l>1){ ddx/=l; ddy/=l; }
                if(Math.hypot(ddx,ddy)<deadzone){ ddx=0; ddy=0; }
                else { ddx*=sens; ddy*=sens; float ll=(float)Math.hypot(ddx,ddy); if(ll>1){ ddx/=ll; ddy/=ll; } }
                dx=ddx; dy=ddy; knobX=0.5f+ddx*0.32f; knobY=0.5f+ddy*0.32f; invalidate(); return true; }
            case MotionEvent.ACTION_UP: case MotionEvent.ACTION_CANCEL:
                dx=0; dy=0; knobX=0.5f; knobY=0.5f; invalidate(); return true;
        }
        return true;
    }
}
