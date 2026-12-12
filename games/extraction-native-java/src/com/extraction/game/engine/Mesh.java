package com.extraction.game.engine;

import java.nio.ByteBuffer;
import java.nio.ByteOrder;
import java.nio.FloatBuffer;
import java.nio.ShortBuffer;

/** Static geometry: unit cube, plane, cylinder, cone, sphere (low-poly).
 *  Vertex format: position(3) + normal(3) + texcoord(2) = 8 floats. */
public class Mesh {
    public final FloatBuffer vb; public final ShortBuffer ib; public final int indexCount;
    public Mesh(float[] verts, short[] idx){
        vb=ByteBuffer.allocateDirect(verts.length*4).order(ByteOrder.nativeOrder()).asFloatBuffer();
        vb.put(verts); vb.position(0);
        ib=ByteBuffer.allocateDirect(idx.length*2).order(ByteOrder.nativeOrder()).asShortBuffer();
        ib.put(idx); ib.position(0);
        indexCount=idx.length;
    }
    private static void quad(java.util.List<Float> v, java.util.List<Short> ix,
        float[] a,float[] b,float[] c,float[] d,float[] n){
        int base=v.size()/8;
        float[][] pts={a,b,c,d}; float[][] uv={{0,1},{1,1},{1,0},{0,0}};
        for(int i=0;i<4;i++){ v.add(pts[i][0]);v.add(pts[i][1]);v.add(pts[i][2]); v.add(n[0]);v.add(n[1]);v.add(n[2]); v.add(uv[i][0]);v.add(uv[i][1]); }
        ix.add((short)base); ix.add((short)(base+1)); ix.add((short)(base+2));
        ix.add((short)base); ix.add((short)(base+2)); ix.add((short)(base+3));
    }
    private static Mesh build(java.util.List<Float> v, java.util.List<Short> ix){
        float[] va=new float[v.size()]; for(int i=0;i<v.size();i++) va[i]=v.get(i);
        short[] ia=new short[ix.size()]; for(int i=0;i<ix.size();i++) ia[i]=ix.get(i);
        return new Mesh(va,ia);
    }
    /** Unit cube centered at origin, size 1. */
    public static Mesh cube(){
        java.util.List<Float> v=new java.util.ArrayList<>(); java.util.List<Short> ix=new java.util.ArrayList<>();
        float h=0.5f;
        quad(v,ix,new float[]{-h,-h,h},new float[]{h,-h,h},new float[]{h,h,h},new float[]{-h,h,h},new float[]{0,0,1});   // front +Z
        quad(v,ix,new float[]{h,-h,-h},new float[]{-h,-h,-h},new float[]{-h,h,-h},new float[]{h,h,-h},new float[]{0,0,-1}); // back
        quad(v,ix,new float[]{h,-h,h},new float[]{h,-h,-h},new float[]{h,h,-h},new float[]{h,h,h},new float[]{1,0,0});   // right
        quad(v,ix,new float[]{-h,-h,-h},new float[]{-h,-h,h},new float[]{-h,h,h},new float[]{-h,h,-h},new float[]{-1,0,0}); // left
        quad(v,ix,new float[]{-h,h,h},new float[]{h,h,h},new float[]{h,h,-h},new float[]{-h,h,-h},new float[]{0,1,0});   // top
        quad(v,ix,new float[]{-h,-h,-h},new float[]{h,-h,-h},new float[]{h,-h,h},new float[]{-h,-h,h},new float[]{0,-1,0}); // bottom
        return build(v,ix);
    }
    /** Ground plane XZ, size 1, normal +Y, UV 0..1 (repeat via texture matrix scale in shader uniform uvScale). */
    public static Mesh plane(){
        java.util.List<Float> v=new java.util.ArrayList<>(); java.util.List<Short> ix=new java.util.ArrayList<>();
        quad(v,ix,new float[]{-0.5f,0,0.5f},new float[]{0.5f,0,0.5f},new float[]{0.5f,0,-0.5f},new float[]{-0.5f,0,-0.5f},new float[]{0,1,0});
        return build(v,ix);
    }
    /** Cylinder radius 0.5 height 1 centered. */
    public static Mesh cylinder(int seg){
        java.util.List<Float> v=new java.util.ArrayList<>(); java.util.List<Short> ix=new java.util.ArrayList<>();
        for(int i=0;i<seg;i++){
            double a1=Math.PI*2*i/seg, a2=Math.PI*2*(i+1)/seg;
            float x1=(float)Math.cos(a1)*0.5f,z1=(float)Math.sin(a1)*0.5f,x2=(float)Math.cos(a2)*0.5f,z2=(float)Math.sin(a2)*0.5f;
            float[] n={(float)Math.cos((a1+a2)/2),0,(float)Math.sin((a1+a2)/2)};
            quad(v,ix,new float[]{x1,-0.5f,z1},new float[]{x2,-0.5f,z2},new float[]{x2,0.5f,z2},new float[]{x1,0.5f,z1},n);
        }
        return build(v,ix);
    }
    /** Cone radius 0.5 height 1, base at -0.5 apex +0.5. */
    public static Mesh cone(int seg){
        java.util.List<Float> v=new java.util.ArrayList<>(); java.util.List<Short> ix=new java.util.ArrayList<>();
        for(int i=0;i<seg;i++){
            double a1=Math.PI*2*i/seg, a2=Math.PI*2*(i+1)/seg;
            float x1=(float)Math.cos(a1)*0.5f,z1=(float)Math.sin(a1)*0.5f,x2=(float)Math.cos(a2)*0.5f,z2=(float)Math.sin(a2)*0.5f;
            int base=v.size()/8;
            float[] n={(float)Math.cos((a1+a2)/2),0.5f,(float)Math.sin((a1+a2)/2)};
            float[][] pts={{x1,-0.5f,z1},{x2,-0.5f,z2},{0,0.5f,0}}; float[][] uv={{0,0},{1,0},{0.5f,1}};
            for(int k=0;k<3;k++){ v.add(pts[k][0]);v.add(pts[k][1]);v.add(pts[k][2]); v.add(n[0]);v.add(n[1]);v.add(n[2]); v.add(uv[k][0]);v.add(uv[k][1]); }
            ix.add((short)base); ix.add((short)(base+1)); ix.add((short)(base+2));
        }
        return build(v,ix);
    }
    /** Sphere radius 0.5. */
    public static Mesh sphere(int seg,int rings){
        java.util.List<Float> v=new java.util.ArrayList<>(); java.util.List<Short> ix=new java.util.ArrayList<>();
        for(int r=0;r<rings;r++){
            double p1=Math.PI*r/rings, p2=Math.PI*(r+1)/rings;
            for(int s=0;s<seg;s++){
                double a1=Math.PI*2*s/seg, a2=Math.PI*2*(s+1)/seg;
                float[][] pts=new float[4][3];
                double[][] ang={{a1,p2},{a2,p2},{a2,p1},{a1,p1}};
                for(int k=0;k<4;k++){ double a=ang[k][0],p=ang[k][1];
                    pts[k][0]=(float)(Math.sin(p)*Math.cos(a)*0.5); pts[k][1]=(float)(Math.cos(p)*0.5); pts[k][2]=(float)(Math.sin(p)*Math.sin(a)*0.5); }
                float[] n={pts[0][0]*2,pts[0][1]*2,pts[0][2]*2};
                quad(v,ix,pts[0],pts[1],pts[2],pts[3],n);
            }
        }
        return build(v,ix);
    }
}
