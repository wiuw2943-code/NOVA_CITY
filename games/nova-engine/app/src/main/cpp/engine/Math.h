#pragma once
#include <cmath>
#include <algorithm>
namespace nova {
struct Vec3 {
    float x{0}, y{0}, z{0};
    Vec3() = default;
    Vec3(float a, float b, float c) : x(a), y(b), z(c) {}
    Vec3 operator+(const Vec3& o) const { return {x+o.x, y+o.y, z+o.z}; }
    Vec3 operator-(const Vec3& o) const { return {x-o.x, y-o.y, z-o.z}; }
    Vec3 operator*(float s) const { return {x*s, y*s, z*s}; }
    Vec3& operator+=(const Vec3& o) { x+=o.x; y+=o.y; z+=o.z; return *this; }
    float length() const { return std::sqrt(x*x+y*y+z*z); }
    Vec3 normalized() const { float l=length(); return l>1e-6f?Vec3(x/l,y/l,z/l):Vec3{}; }
};
inline float dot(const Vec3&a,const Vec3&b){return a.x*b.x+a.y*b.y+a.z*b.z;}
inline Vec3 cross(const Vec3&a,const Vec3&b){return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
inline float clampf(float v,float lo,float hi){return std::max(lo,std::min(hi,v));}
inline float lerpf(float a,float b,float t){return a+(b-a)*t;}

struct Mat4 {
    float m[16]{};
    static Mat4 identity(){ Mat4 r; r.m[0]=r.m[5]=r.m[10]=r.m[15]=1; return r; }
    static Mat4 perspective(float fov,float aspect,float n,float f){ Mat4 r; float t=1.0f/std::tan(fov*.5f); r.m[0]=t/aspect;r.m[5]=t;r.m[10]=(f+n)/(n-f);r.m[11]=-1;r.m[14]=(2*f*n)/(n-f);return r; }
    static Mat4 translation(float x,float y,float z){ Mat4 r=identity();r.m[12]=x;r.m[13]=y;r.m[14]=z;return r; }
    static Mat4 translation(Vec3 v){ return translation(v.x,v.y,v.z); }
    static Mat4 scale(float x,float y,float z){ Mat4 r=identity();r.m[0]=x;r.m[5]=y;r.m[10]=z;return r; }
    static Mat4 rotationX(float a){ Mat4 r=identity();float c=std::cos(a),s=std::sin(a);r.m[5]=c;r.m[6]=s;r.m[9]=-s;r.m[10]=c;return r; }
    static Mat4 rotationY(float a){ Mat4 r=identity();float c=std::cos(a),s=std::sin(a);r.m[0]=c;r.m[2]=-s;r.m[8]=s;r.m[10]=c;return r; }
    static Mat4 rotationZ(float a){ Mat4 r=identity();float c=std::cos(a),s=std::sin(a);r.m[0]=c;r.m[1]=s;r.m[4]=-s;r.m[5]=c;return r; }
};
inline Mat4 operator*(const Mat4&a,const Mat4&b){ Mat4 r; for(int c=0;c<4;c++)for(int row=0;row<4;row++)for(int k=0;k<4;k++)r.m[c*4+row]+=a.m[k*4+row]*b.m[c*4+k];return r; }
inline Mat4 lookAt(Vec3 eye,Vec3 center,Vec3 up){
    Vec3 f=(center-eye).normalized(), s=cross(f,up).normalized(), u=cross(s,f);
    Mat4 r=Mat4::identity();
    r.m[0]=s.x;r.m[1]=u.x;r.m[2]=-f.x;r.m[4]=s.y;r.m[5]=u.y;r.m[6]=-f.y;r.m[8]=s.z;r.m[9]=u.z;r.m[10]=-f.z;
    r.m[12]=-dot(s,eye);r.m[13]=-dot(u,eye);r.m[14]=dot(f,eye);return r;
}

struct AABB {
    Vec3 min, max;
    bool overlaps(const AABB& o) const {
        return min.x<o.max.x && max.x>o.min.x && min.y<o.max.y && max.y>o.min.y && min.z<o.max.z && max.z>o.min.z;
    }
    static AABB fromCenterHalf(Vec3 c, Vec3 h){ return {{c.x-h.x,c.y-h.y,c.z-h.z},{c.x+h.x,c.y+h.y,c.z+h.z}}; }
};
}
