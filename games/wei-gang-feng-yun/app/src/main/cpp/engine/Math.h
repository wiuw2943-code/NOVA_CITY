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

// View frustum from a view-projection matrix (Gribb-Hartmann plane extraction).
// Mat4 is column-major (m[c*4+row]). Planes point inward: a point is inside
// when dot(n,p)+d >= 0 for all six planes.
struct Frustum {
    float p[6][4]{};
    static Frustum fromVP(const Mat4& vp){
        Frustum f;
        auto row=[&](int r,int c){ return vp.m[c*4+r]; };
        // left, right, bottom, top, near, far
        const int idx[6][2]={{0,1},{0,-1},{1,1},{1,-1},{2,1},{2,-1}};
        for(int i=0;i<6;i++){
            int r=idx[i][0]; float s=(float)idx[i][1];
            float a=row(3,0)+s*row(r,0), b=row(3,1)+s*row(r,1), c=row(3,2)+s*row(r,2), d=row(3,3)+s*row(r,3);
            float l=std::sqrt(a*a+b*b+c*c); if(l<1e-8f) l=1.0f;
            f.p[i][0]=a/l; f.p[i][1]=b/l; f.p[i][2]=c/l; f.p[i][3]=d/l;
        }
        return f;
    }
    bool sphereVisible(Vec3 c, float r) const {
        for(int i=0;i<6;i++)
            if(p[i][0]*c.x+p[i][1]*c.y+p[i][2]*c.z+p[i][3] < -r) return false;
        return true;
    }
    bool aabbVisible(const AABB& b) const {
        for(int i=0;i<6;i++){
            Vec3 pv{ p[i][0]>=0?b.max.x:b.min.x, p[i][1]>=0?b.max.y:b.min.y, p[i][2]>=0?b.max.z:b.min.z };
            if(p[i][0]*pv.x+p[i][1]*pv.y+p[i][2]*pv.z+p[i][3] < 0) return false;
        }
        return true;
    }
};
}
