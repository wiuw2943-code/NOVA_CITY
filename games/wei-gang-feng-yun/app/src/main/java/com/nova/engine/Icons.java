package com.nova.engine;

import android.graphics.Bitmap;
import android.graphics.Canvas;
import android.graphics.Color;
import android.graphics.Paint;
import android.graphics.Path;
import android.graphics.RectF;
import java.util.HashMap;

/** 0.8: programmatically drawn UI icons (no image assets). Vice City neon palette:
 *  pink #FF2E88, cyan #00E5FF, sunset orange, purple, gold on dark glass.
 *  All icons are drawn in a 100x100 design space and cached by key+size. */
public class Icons {
    public static final int PINK = Color.rgb(255,46,136);
    public static final int CYAN = Color.rgb(0,229,255);
    public static final int ORANGE = Color.rgb(255,140,66);
    public static final int PURPLE = Color.rgb(176,107,255);
    public static final int GOLD = Color.rgb(255,209,102);
    public static final int BODY = Color.rgb(24,24,34);
    public static final int WOOD = Color.rgb(150,96,52);

    private static final HashMap<String,Bitmap> CACHE = new HashMap<String,Bitmap>();

    private static Bitmap make(String key, int size, Drawer d){
        String k = key+"@"+size;
        Bitmap b = CACHE.get(k);
        if(b!=null) return b;
        b = Bitmap.createBitmap(Math.max(8,size), Math.max(8,size), Bitmap.Config.ARGB_8888);
        Canvas c = new Canvas(b);
        c.scale(size/100f, size/100f);
        Paint p = new Paint(Paint.ANTI_ALIAS_FLAG);
        d.draw(c, p);
        CACHE.put(k, b);
        return b;
    }
    private interface Drawer { void draw(Canvas c, Paint p); }

    private static void rect(Canvas c, Paint p, int color, float x, float y, float w, float h){
        p.setStyle(Paint.Style.FILL); p.setColor(color); c.drawRect(x, y, x+w, y+h, p);
    }
    private static void rrect(Canvas c, Paint p, int color, float x, float y, float w, float h, float r){
        p.setStyle(Paint.Style.FILL); p.setColor(color); c.drawRoundRect(new RectF(x, y, x+w, y+h), r, r, p);
    }
    private static void circ(Canvas c, Paint p, int color, float x, float y, float r){
        p.setStyle(Paint.Style.FILL); p.setColor(color); c.drawCircle(x, y, r, p);
    }
    private static void line(Canvas c, Paint p, int color, float x1, float y1, float x2, float y2, float w){
        p.setStyle(Paint.Style.STROKE); p.setColor(color); p.setStrokeWidth(w); p.setStrokeCap(Paint.Cap.ROUND);
        c.drawLine(x1, y1, x2, y2, p); p.setStyle(Paint.Style.FILL);
    }
    private static void poly(Canvas c, Paint p, int color, float[] pts){
        Path path = new Path(); path.moveTo(pts[0], pts[1]);
        for(int i=2;i<pts.length;i+=2) path.lineTo(pts[i], pts[i+1]);
        path.close(); p.setStyle(Paint.Style.FILL); p.setColor(color); c.drawPath(path, p);
    }

    // ---------------- weapons (side silhouettes) ----------------
    public static Bitmap weapon(final String id, int size){
        return make("w:"+id, size, new Drawer(){ public void draw(Canvas c, Paint p){
            if(id.equals("knife")){
                poly(c,p,Color.rgb(200,210,220), new float[]{12,62, 78,30, 88,26, 30,70});
                rrect(c,p,BODY, 8,60, 22,12, 4);
                line(c,p,CYAN, 30,62, 80,32, 3);
            } else if(id.equals("pistol")){
                rrect(c,p,BODY, 14,34, 62,14, 4);           // slide
                rect(c,p,BODY, 70,40, 14,8);                 // muzzle
                poly(c,p,BODY, new float[]{22,48, 38,48, 34,82, 18,82}); // grip
                rect(c,p,CYAN, 20,30, 4,6);                  // rear sight
                line(c,p,PINK, 16,52, 74,52, 3);
            } else if(id.equals("mosin")){
                rect(c,p,WOOD, 6,48, 56,12);                 // full wood stock
                rect(c,p,BODY, 30,42, 66,6);                 // long barrel
                rect(c,p,BODY, 88,40, 8,10);                 // muzzle
                rrect(c,p,BODY, 44,30, 22,8, 4);             // scope
                line(c,p,CYAN, 46,34, 64,34, 3);
                poly(c,p,WOOD, new float[]{6,48, 6,66, 18,60, 22,48}); // butt
                line(c,p,BODY, 56,60, 52,74, 5);             // bolt handle hint
            } else if(id.equals("s12k")){
                rect(c,p,BODY, 10,42, 74,10);                // thick barrel
                rect(c,p,BODY, 80,40, 12,14);                // muzzle brake
                rrect(c,p,WOOD, 34,52, 22,10, 3);            // pump
                rect(c,p,BODY, 26,52, 8,18);                 // grip
                poly(c,p,BODY, new float[]{4,42, 12,42, 10,62, 4,62}); // stock
                line(c,p,ORANGE, 12,47, 90,47, 3);
            } else if(id.equals("mp5")){
                rrect(c,p,BODY, 16,40, 52,13, 5);            // receiver
                rect(c,p,BODY, 66,43, 24,7);                 // suppressor
                poly(c,p,BODY, new float[]{40,53, 52,53, 46,78, 34,74}); // curved mag
                rect(c,p,BODY, 8,44, 10,6);                  // retracted stock
                rect(c,p,BODY, 26,53, 7,16);                 // grip
                line(c,p,CYAN, 18,46, 64,46, 3);
            } else if(id.equals("m4a1")){
                rect(c,p,BODY, 12,40, 66,11);                // receiver+barrel
                rect(c,p,BODY, 76,42, 16,7);                 // muzzle
                rect(c,p,BODY, 28,32, 26,7);                 // carry handle
                poly(c,p,BODY, new float[]{44,51, 56,51, 54,76, 42,76}); // straight mag
                rect(c,p,BODY, 30,51, 7,17);                 // grip
                poly(c,p,BODY, new float[]{4,40, 14,40, 12,58, 4,58}); // telescopic stock
                line(c,p,CYAN, 14,45, 90,45, 3);
            } else { // akm default
                rect(c,p,BODY, 14,40, 68,11);                // receiver+barrel
                rect(c,p,BODY, 80,41, 12,8);                 // muzzle
                poly(c,p,WOOD, new float[]{2,40, 16,40, 14,62, 2,62}); // wood stock
                poly(c,p,BODY, new float[]{42,51, 56,51, 62,74, 48,78}); // curved mag
                rect(c,p,BODY, 28,51, 7,16);                 // grip
                rect(c,p,BODY, 66,34, 4,8);                  // front sight
                line(c,p,PINK, 16,45, 90,45, 3);
            }
        }});
    }

    // ---------------- items (by Chinese name keywords) ----------------
    public static Bitmap item(final String name, final int rarity, int size){
        return make("i:"+name+":"+rarity, size, new Drawer(){ public void draw(Canvas c, Paint p){
            String n = name==null?"":name;
            if(n.contains("绷带")){
                rrect(c,p,Color.rgb(235,225,200), 18,30, 64,40, 10);
                rect(c,p,Color.rgb(230,60,60), 44,38, 12,24); rect(c,p,Color.rgb(230,60,60), 38,44, 24,12);
            } else if(n.contains("止痛")||n.contains("药丸")){
                c.save(); c.rotate(-30,50,50);
                rrect(c,p,Color.rgb(230,60,60), 22,40, 28,20, 10);
                rrect(c,p,Color.WHITE, 50,40, 28,20, 10);
                c.restore();
            } else if(n.contains("手术")){
                rrect(c,p,Color.WHITE, 16,28, 68,44, 8);
                rect(c,p,Color.rgb(230,60,60), 44,36, 12,28); rect(c,p,Color.rgb(230,60,60), 36,44, 28,12);
                line(c,p,CYAN, 24,64, 76,64, 4);
            } else if(n.contains("医疗")){
                rrect(c,p,Color.rgb(245,245,245), 14,26, 72,48, 8);
                rect(c,p,Color.rgb(230,60,60), 42,34, 16,32); rect(c,p,Color.rgb(230,60,60), 34,42, 32,16);
            } else if(n.contains("防弹")||n.contains("护甲")){
                poly(c,p,Color.rgb(70,90,60), new float[]{30,16, 44,24, 56,24, 70,16, 78,30, 72,84, 28,84, 22,30});
                rect(c,p,Color.rgb(90,115,80), 36,40, 28,30);
                line(c,p,GOLD, 36,55, 64,55, 4);
            } else if(n.contains("显卡")){
                rrect(c,p,Color.rgb(30,90,50), 12,34, 76,34, 4);
                circ(c,p,BODY, 34,51, 11); circ(c,p,CYAN, 34,51, 5);
                circ(c,p,BODY, 62,51, 11); circ(c,p,CYAN, 62,51, 5);
                rect(c,p,GOLD, 16,68, 40,6);
            } else if(n.contains("金条")||n.contains("金")){
                poly(c,p,GOLD, new float[]{22,64, 30,42, 70,42, 78,64});
                poly(c,p,Color.rgb(255,230,150), new float[]{30,42, 70,42, 64,50, 36,50});
                poly(c,p,Color.rgb(220,170,60), new float[]{26,74, 32,64, 68,64, 74,74});
            } else if(n.contains("现金")||n.contains("钞")||n.contains("币")){
                rrect(c,p,Color.rgb(80,180,110), 10,30, 80,40, 6);
                circ(c,p,Color.rgb(230,255,235), 50,50, 12);
                p.setColor(Color.rgb(30,110,60)); p.setTextSize(20); p.setTextAlign(Paint.Align.CENTER);
                c.drawText("¥",50,57,p);
            } else if(n.contains("罐头")||n.contains("食物")){
                rrect(c,p,Color.rgb(200,90,60), 30,22, 40,56, 6);
                rect(c,p,Color.rgb(240,200,120), 30,40, 40,20);
            } else if(n.contains("饮料")||n.contains("汽水")||n.contains("水")){
                rrect(c,p,CYAN, 38,32, 24,46, 8);
                rect(c,p,CYAN, 44,22, 12,12); rect(c,p,PINK, 42,16, 16,8);
                rect(c,p,Color.WHITE, 38,48, 24,14);
            } else if(n.contains("工具")||n.contains("扳手")){
                line(c,p,Color.rgb(190,200,210), 34,66, 66,34, 13);
                circ(c,p,Color.rgb(190,200,210), 68,32, 13);
                circ(c,p,Color.TRANSPARENT, 74,26, 8);
            } else if(n.contains("子弹")||n.contains("弹药")){
                poly(c,p,GOLD, new float[]{42,66, 42,34, 50,18, 58,34, 58,66});
                rect(c,p,Color.rgb(180,130,60), 40,66, 20,12);
            } else if(n.contains("军刀")||n.contains("匕首")){
                poly(c,p,Color.rgb(200,210,220), new float[]{16,66, 76,28, 86,24, 30,74});
                rrect(c,p,BODY, 10,62, 24,12, 4);
            } else if(n.contains("枪")){
                c.drawBitmap(weapon("akm",100),0,0,p);
            } else {
                // generic loot box tinted by rarity
                int[] rc={Color.rgb(232,232,232),Color.rgb(95,211,95),Color.rgb(77,163,255),Color.rgb(176,107,255),Color.rgb(255,207,63)};
                int col=rc[Math.max(0,Math.min(4,rarity))];
                rrect(c,p,Color.rgb(90,70,50), 16,34, 68,42, 6);
                rect(c,p,Color.rgb(120,95,65), 16,34, 68,12);
                circ(c,p,col, 50,60, 8);
            }
        }});
    }

    // ---------------- HUD status ----------------
    public static Bitmap status(final String key, int size){
        return make("s:"+key, size, new Drawer(){ public void draw(Canvas c, Paint p){
            if(key.equals("heart")){
                Path h=new Path(); h.moveTo(50,84);
                h.cubicTo(8,58, 14,18, 36,16); h.cubicTo(46,15, 50,22, 50,28);
                h.cubicTo(50,22, 54,15, 64,16); h.cubicTo(86,18, 92,58, 50,84);
                p.setStyle(Paint.Style.FILL); p.setColor(PINK); c.drawPath(h,p);
            } else if(key.equals("shield")){
                poly(c,p,CYAN, new float[]{50,10, 82,22, 82,48, 50,90, 18,48, 18,22});
                poly(c,p,Color.rgb(10,60,80), new float[]{50,20, 72,29, 72,47, 50,78, 28,47, 28,29});
            } else if(key.equals("bolt")){
                poly(c,p,GOLD, new float[]{56,6, 26,54, 46,54, 40,94, 76,42, 54,42});
            } else if(key.equals("drop")){
                Path d=new Path(); d.moveTo(50,8);
                d.cubicTo(50,8, 80,46, 80,62); d.cubicTo(80,80, 66,92, 50,92);
                d.cubicTo(34,92, 20,80, 20,62); d.cubicTo(20,46, 50,8, 50,8);
                p.setStyle(Paint.Style.FILL); p.setColor(Color.rgb(240,50,50)); c.drawPath(d,p);
            } else if(key.equals("bone")){
                c.save(); c.rotate(-35,50,50);
                rrect(c,p,Color.rgb(240,238,230), 22,42, 56,16, 8);
                circ(c,p,Color.rgb(240,238,230), 22,40, 10); circ(c,p,Color.rgb(240,238,230), 22,60, 10);
                circ(c,p,Color.rgb(240,238,230), 78,40, 10); circ(c,p,Color.rgb(240,238,230), 78,60, 10);
                c.restore();
                line(c,p,Color.rgb(240,50,50), 42,30, 58,70, 5);
            } else { // pill
                c.save(); c.rotate(-30,50,50);
                rrect(c,p,PURPLE, 22,40, 28,20, 10);
                rrect(c,p,Color.WHITE, 50,40, 28,20, 10);
                c.restore();
            }
        }});
    }

    // ---------------- menu ----------------
    public static Bitmap menu(final String key, int size){
        return make("m:"+key, size, new Drawer(){ public void draw(Canvas c, Paint p){
            if(key.equals("start")){
                poly(c,p,PINK, new float[]{30,18, 30,82, 84,50});
                poly(c,p,Color.rgb(255,120,170), new float[]{38,30, 38,70, 70,50});
            } else if(key.equals("warehouse")){
                rrect(c,p,ORANGE, 14,32, 72,46, 6);
                rect(c,p,Color.rgb(255,180,110), 14,32, 72,14);
                rect(c,p,BODY, 44,50, 12,12);
            } else if(key.equals("contacts")){
                circ(c,p,CYAN, 50,34, 17);
                Path s=new Path(); s.moveTo(18,86); s.cubicTo(22,62, 36,56, 50,56); s.cubicTo(64,56, 78,62, 82,86); s.close();
                p.setStyle(Paint.Style.FILL); p.setColor(CYAN); c.drawPath(s,p);
            } else if(key.equals("tasks")){
                rrect(c,p,Color.WHITE, 24,14, 52,72, 6);
                rect(c,p,PURPLE, 40,8, 20,14);
                line(c,p,PINK, 34,46, 46,58, 7); line(c,p,PINK, 46,58, 68,32, 7);
            } else if(key.equals("market")){
                circ(c,p,GOLD, 50,50, 34);
                circ(c,p,Color.rgb(255,230,150), 50,50, 27);
                p.setColor(Color.rgb(160,110,20)); p.setTextSize(34); p.setTextAlign(Paint.Align.CENTER);
                p.setTypeface(android.graphics.Typeface.DEFAULT_BOLD);
                c.drawText("¥",50,62,p);
            } else if(key.equals("modding")){
                c.drawBitmap(weapon("m4a1",100),0,0,p);
            } else if(key.equals("settings")){
                circ(c,p,Color.rgb(200,210,220), 50,50, 26);
                for(int i=0;i<8;i++){
                    double a=i*Math.PI/4;
                    line(c,p,Color.rgb(200,210,220), 50+(float)Math.cos(a)*26, 50+(float)Math.sin(a)*26,
                         50+(float)Math.cos(a)*38, 50+(float)Math.sin(a)*38, 11);
                }
                circ(c,p,BODY, 50,50, 13);
            } else if(key.equals("update")){
                p.setStyle(Paint.Style.STROKE); p.setColor(CYAN); p.setStrokeWidth(9); p.setStrokeCap(Paint.Cap.ROUND);
                c.drawArc(new RectF(20,20,80,80), -40, 280, false, p);
                poly(c,p,CYAN, new float[]{84,14, 62,30, 90,38});
                p.setStyle(Paint.Style.FILL);
            } else if(key.equals("net")){ // LAN: globe + nodes (home 联机 button, 2026-12-05)
                p.setStyle(Paint.Style.STROKE); p.setColor(CYAN); p.setStrokeWidth(6);
                c.drawCircle(50,50,34,p);
                c.drawArc(new RectF(34,16,66,84), 90, 180, false, p);
                c.drawArc(new RectF(34,16,66,84), 270, 180, false, p);
                line(c,p,CYAN,16,50,84,50,5);
                p.setStyle(Paint.Style.FILL);
                circ(c,p,PINK, 50,16, 7); circ(c,p,PINK, 20,68, 7); circ(c,p,PINK, 80,68, 7);
            } else if(key.equals("map")){ // folded map + pin (phone 地图 app, 2026-12-05)
                poly(c,p,Color.rgb(120,220,150), new float[]{14,26, 38,18, 62,26, 86,18, 86,74, 62,82, 38,74, 14,82});
                line(c,p,Color.rgb(60,150,90),38,18,38,74,4); line(c,p,Color.rgb(60,150,90),62,26,62,82,4);
                Path pin=new Path(); pin.moveTo(50,66);
                pin.cubicTo(34,48, 36,30, 50,30); pin.cubicTo(64,30, 66,48, 50,66);
                p.setStyle(Paint.Style.FILL); p.setColor(PINK); c.drawPath(pin,p);
                circ(c,p,Color.WHITE, 50,44, 6);
            } else if(key.equals("phone")){
                rrect(c,p,BODY, 30,10, 40,80, 10);
                rrect(c,p,CYAN, 36,20, 28,52, 4);
                circ(c,p,PINK, 50,80, 4);
            } else if(key.equals("car")){
                rrect(c,p,PINK, 10,52, 80,20, 8);
                poly(c,p,PINK, new float[]{24,52, 36,34, 64,34, 76,52});
                rect(c,p,CYAN, 38,38, 24,12);
                circ(c,p,BODY, 28,74, 10); circ(c,p,BODY, 72,74, 10);
                circ(c,p,Color.WHITE, 28,74, 4); circ(c,p,Color.WHITE, 72,74, 4);
            } else if(key.equals("free")){ // story round: free roam = open road
                poly(c,p,Color.rgb(120,220,150), new float[]{38,90, 48,10, 56,10, 66,90});
                line(c,p,Color.WHITE,52,20,52,34,5); line(c,p,Color.WHITE,52,44,52,58,5); line(c,p,Color.WHITE,52,68,52,82,5);
            } else if(key.equals("mission")){ // story round: mission mode = clipboard
                rrect(c,p,Color.WHITE, 24,14, 52,72, 6);
                rect(c,p,PURPLE, 40,8, 20,14);
                line(c,p,PINK, 34,46, 46,58, 7); line(c,p,PINK, 46,58, 68,32, 7);
            } else if(key.equals("star")){
                Path s=new Path();
                for(int i=0;i<10;i++){
                    double a=-Math.PI/2 + i*Math.PI/5;
                    float r=(i%2==0)?40:17;
                    float x=50+(float)Math.cos(a)*r, y=52+(float)Math.sin(a)*r;
                    if(i==0) s.moveTo(x,y); else s.lineTo(x,y);
                }
                s.close(); p.setStyle(Paint.Style.FILL); p.setColor(GOLD); c.drawPath(s,p);
            } else {
                circ(c,p,CYAN, 50,50, 30);
            }
        }});
    }

    // ---------------- 0.9.9 HUD button icons (no text labels on buttons) ----------------
    // Original geometric icons, drawn in the same 100x100 design space.
    public static Bitmap button(final String key, int size){
        return make("b:"+key, size, new Drawer(){ public void draw(Canvas c, Paint p){
            int W=Color.WHITE;
            if(key.equals("fire")){ // crosshair
                p.setStyle(Paint.Style.STROKE); p.setColor(Color.rgb(255,90,90)); p.setStrokeWidth(7);
                c.drawCircle(50,50,30,p); p.setStyle(Paint.Style.FILL);
                line(c,p,Color.rgb(255,90,90),50,6,50,26,7); line(c,p,Color.rgb(255,90,90),50,74,50,94,7);
                line(c,p,Color.rgb(255,90,90),6,50,26,50,7); line(c,p,Color.rgb(255,90,90),74,50,94,50,7);
                circ(c,p,Color.rgb(255,90,90),50,50,5);
            } else if(key.equals("ads")){ // scope
                p.setStyle(Paint.Style.STROKE); p.setColor(CYAN); p.setStrokeWidth(6);
                c.drawCircle(50,50,34,p); p.setStyle(Paint.Style.FILL);
                line(c,p,CYAN,50,16,50,84,4); line(c,p,CYAN,16,50,84,50,4);
                circ(c,p,CYAN,50,50,4);
            } else if(key.equals("jump")){ // up arrow over ground line
                poly(c,p,Color.rgb(120,255,150), new float[]{50,12, 78,48, 60,48, 60,78, 40,78, 40,48, 22,48});
                line(c,p,W,18,90,82,90,7);
            } else if(key.equals("door")){
                rrect(c,p,WOOD, 26,10, 48,80, 4);
                rect(c,p,Color.rgb(190,130,80), 34,20, 32,26);
                circ(c,p,GOLD, 66,52, 5);
            } else if(key.equals("car")){
                c.drawBitmap(menu("car",100),0,0,p);
            } else if(key.equals("loot")){ // crate
                rrect(c,p,ORANGE, 16,28, 68,52, 5);
                line(c,p,Color.rgb(160,90,30),16,44,84,44,6);
                line(c,p,Color.rgb(160,90,30),50,28,50,80,6);
                rect(c,p,GOLD, 42,48, 16,12);
            } else if(key.equals("reload")){ // circular arrow
                p.setStyle(Paint.Style.STROKE); p.setColor(W); p.setStrokeWidth(9); p.setStrokeCap(Paint.Cap.ROUND);
                c.drawArc(new RectF(18,18,82,82), -30, 270, false, p);
                poly(c,p,W, new float[]{86,12, 62,26, 92,34});
                p.setStyle(Paint.Style.FILL);
            } else if(key.equals("swap")){ // two opposing arrows
                line(c,p,CYAN,20,36,72,36,8); poly(c,p,CYAN, new float[]{72,24, 88,36, 72,48});
                line(c,p,PINK,80,64,28,64,8); poly(c,p,PINK, new float[]{28,52, 12,64, 28,76});
            } else if(key.equals("med")){ // cross
                rect(c,p,Color.rgb(255,80,80), 40,16, 20,68);
                rect(c,p,Color.rgb(255,80,80), 16,40, 68,20);
            } else if(key.equals("view")){ // eye
                Path e=new Path(); e.moveTo(8,50); e.cubicTo(28,22, 72,22, 92,50); e.cubicTo(72,78, 28,78, 8,50); e.close();
                p.setStyle(Paint.Style.FILL); p.setColor(W); c.drawPath(e,p);
                circ(c,p,CYAN,50,50,13); circ(c,p,BODY,50,50,6);
            } else if(key.equals("crouch")){ // down arrow
                poly(c,p,Color.rgb(120,200,255), new float[]{50,88, 22,52, 40,52, 40,22, 60,22, 60,52, 78,52});
                line(c,p,W,18,12,82,12,7);
            } else if(key.equals("bag")){ // backpack
                rrect(c,p,Color.rgb(90,140,255), 24,26, 52,58, 10);
                rrect(c,p,Color.rgb(60,100,200), 36,12, 28,18, 8);
                rrect(c,p,Color.rgb(160,200,255), 36,48, 28,24, 5);
            // place/dig icons removed 2026-12-05 (voxel buttons deleted; no callers left)
            } else if(key.equals("pause")){
                rect(c,p,W, 28,18, 16,64); rect(c,p,W, 56,18, 16,64);
            } else if(key.equals("settings")){
                c.drawBitmap(menu("settings",100),0,0,p);
            } else if(key.equals("horn")){ // speaker + waves
                poly(c,p,GOLD, new float[]{16,40, 34,40, 56,22, 56,78, 34,60, 16,60});
                p.setStyle(Paint.Style.STROKE); p.setColor(GOLD); p.setStrokeWidth(6); p.setStrokeCap(Paint.Cap.ROUND);
                c.drawArc(new RectF(52,30,84,70), -50, 100, false, p);
                c.drawArc(new RectF(58,22,94,78), -50, 100, false, p);
                p.setStyle(Paint.Style.FILL);
            } else if(key.equals("gas")){ // pedal up arrow
                poly(c,p,Color.rgb(120,255,150), new float[]{50,10, 80,44, 62,44, 62,74, 38,74, 38,44, 20,44});
                rrect(c,p,Color.rgb(60,180,90), 30,80, 40,10, 4);
            } else if(key.equals("brake")){ // octagon
                float[] pts=new float[16];
                for(int i=0;i<8;i++){ double a=Math.PI/8+i*Math.PI/4; pts[i*2]=50+(float)Math.cos(a)*38; pts[i*2+1]=50+(float)Math.sin(a)*38; }
                poly(c,p,Color.rgb(230,60,60), pts);
                rect(c,p,W, 30,44, 40,12);
            } else if(key.equals("reverse")){ // down arrow (reverse)
                poly(c,p,ORANGE, new float[]{50,90, 20,56, 38,56, 38,26, 62,26, 62,56, 80,56});
                rrect(c,p,Color.rgb(200,110,40), 30,12, 40,10, 4);
            } else if(key.equals("left")){
                poly(c,p,W, new float[]{70,16, 28,50, 70,84});
            } else if(key.equals("right")){
                poly(c,p,W, new float[]{30,16, 72,50, 30,84});
            } else if(key.equals("hand")){ // handbrake: P in circle
                p.setStyle(Paint.Style.STROKE); p.setColor(W); p.setStrokeWidth(7);
                c.drawCircle(50,50,36,p); p.setStyle(Paint.Style.FILL);
                p.setColor(W); p.setTextSize(52); p.setTextAlign(Paint.Align.CENTER);
                p.setTypeface(android.graphics.Typeface.DEFAULT_BOLD);
                c.drawText("P",50,68,p);
            } else if(key.equals("flyup")){
                poly(c,p,CYAN, new float[]{50,8, 76,40, 58,40, 58,64, 42,64, 42,40, 24,40});
                line(c,p,CYAN,26,80,74,80,6); line(c,p,CYAN,34,92,66,92,6);
            } else if(key.equals("flydown")){
                poly(c,p,CYAN, new float[]{50,92, 24,60, 42,60, 42,36, 58,36, 58,60, 76,60});
                line(c,p,CYAN,26,20,74,20,6); line(c,p,CYAN,34,8,66,8,6);
            } else {
                circ(c,p,CYAN, 50,50, 30);
            }
        }});}
}
