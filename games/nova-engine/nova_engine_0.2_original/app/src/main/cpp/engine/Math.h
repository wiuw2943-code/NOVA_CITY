#pragma once
#include <cmath>
#include <algorithm>
namespace nova {
struct Vec3 { float x{0},y{0},z{0}; Vec3()=default; Vec3(float a,float b,float c):x(a),y(b),z(c){} };
struct Mat4 {
 float m[16]{};
 static Mat4 identity(){ Mat4 r; r.m[0]=r.m[5]=r.m[10]=r.m[15]=1; return r; }
 static Mat4 perspective(float fov,float aspect,float n,float f){ Mat4 r; float t=1.0f/std::tan(fov*.5f); r.m[0]=t/aspect;r.m[5]=t;r.m[10]=(f+n)/(n-f);r.m[11]=-1;r.m[14]=(2*f*n)/(n-f);return r; }
 static Mat4 translation(float x,float y,float z){ Mat4 r=identity();r.m[12]=x;r.m[13]=y;r.m[14]=z;return r; }
 static Mat4 scale(float x,float y,float z){ Mat4 r=identity();r.m[0]=x;r.m[5]=y;r.m[10]=z;return r; }
 static Mat4 rotationX(float a){ Mat4 r=identity();float c=std::cos(a),s=std::sin(a);r.m[5]=c;r.m[6]=s;r.m[9]=-s;r.m[10]=c;return r; }
 static Mat4 rotationY(float a){ Mat4 r=identity();float c=std::cos(a),s=std::sin(a);r.m[0]=c;r.m[2]=-s;r.m[8]=s;r.m[10]=c;return r; }
 static Mat4 rotationZ(float a){ Mat4 r=identity();float c=std::cos(a),s=std::sin(a);r.m[0]=c;r.m[1]=s;r.m[4]=-s;r.m[5]=c;return r; }
};
inline Mat4 operator*(const Mat4&a,const Mat4&b){ Mat4 r; for(int c=0;c<4;c++)for(int row=0;row<4;row++)for(int k=0;k<4;k++)r.m[c*4+row]+=a.m[k*4+row]*b.m[c*4+k];return r; }
inline Mat4 lookAt(Vec3 eye,Vec3 center,Vec3 up){
 auto norm=[](Vec3 v){float l=std::sqrt(v.x*v.x+v.y*v.y+v.z*v.z);return Vec3(v.x/l,v.y/l,v.z/l);};
 auto cross=[](Vec3 a,Vec3 b){return Vec3(a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x);};
 auto dot=[](Vec3 a,Vec3 b){return a.x*b.x+a.y*b.y+a.z*b.z;};
 Vec3 f=norm(Vec3(center.x-eye.x,center.y-eye.y,center.z-eye.z)),s=norm(cross(f,up)),u=cross(s,f); Mat4 r=Mat4::identity();
 r.m[0]=s.x;r.m[1]=u.x;r.m[2]=-f.x;r.m[4]=s.y;r.m[5]=u.y;r.m[6]=-f.y;r.m[8]=s.z;r.m[9]=u.z;r.m[10]=-f.z;r.m[12]=-dot(s,eye);r.m[13]=-dot(u,eye);r.m[14]=dot(f,eye);return r;
}
}
