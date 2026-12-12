#include "Renderer.h"
#include "Signs.h" // 0.9 generated Chinese sign textures (tools/make_signs.py)
#include "RoundedBox.h" // 0.9.7 rounded/beveled box generator
#include <android/log.h>
#include <cmath>
#include <algorithm>
#include <cstring>
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR,"NOVA_ENGINE",__VA_ARGS__)
namespace nova {
static GLuint compile(GLenum type,const char* src){GLuint s=glCreateShader(type);glShaderSource(s,1,&src,nullptr);glCompileShader(s);GLint ok=0;glGetShaderiv(s,GL_COMPILE_STATUS,&ok);if(!ok){char log[1024];glGetShaderInfoLog(s,sizeof(log),nullptr,log);LOGE("Shader: %s",log);glDeleteShader(s);return 0;}return s;}
static GLuint program(const char* vs,const char* fs){GLuint a=compile(GL_VERTEX_SHADER,vs),b=compile(GL_FRAGMENT_SHADER,fs);if(!a||!b)return 0;GLuint p=glCreateProgram();glAttachShader(p,a);glAttachShader(p,b);glLinkProgram(p);glDeleteShader(a);glDeleteShader(b);GLint ok=0;glGetProgramiv(p,GL_LINK_STATUS,&ok);if(!ok){char log[1024];glGetProgramInfoLog(p,sizeof(log),nullptr,log);LOGE("Link: %s",log);glDeleteProgram(p);return 0;}return p;}

static const char* sceneVS="#version 300 es\nlayout(location=0) in vec3 aPos; layout(location=1) in vec3 aNorm; layout(location=2) in vec2 aUv; uniform mat4 uMVP; uniform mat4 uModel; uniform float uUvScale; out vec3 vNorm; out vec3 vWorld; out vec2 vUv; void main(){vNorm=mat3(uModel)*aNorm; vec4 w=uModel*vec4(aPos,1.0); vWorld=w.xyz; vUv=aUv*uUvScale; gl_Position=uMVP*vec4(aPos,1.0);}";
static const char* sceneFS="#version 300 es\nprecision highp float; in vec3 vNorm; in vec3 vWorld; in vec2 vUv; uniform vec4 uTint; uniform vec3 uLight; uniform vec3 uCam; uniform vec3 uFog; uniform vec3 uSun; uniform float uFogDist; uniform sampler2D uTex; uniform float uUseTex; uniform float uEmissive; uniform vec3 uEmissiveColor; out vec4 frag; void main(){vec3 n=normalize(vNorm); vec3 L=normalize(uLight); float d=max(dot(n,L),0.0); vec3 V=normalize(uCam-vWorld); vec3 H=normalize(L+V); float spec=pow(max(dot(n,H),0.0),28.0)*0.22; float hemi=0.5+0.5*n.y; vec3 base=uTint.rgb; vec3 txc=vec3(1.0); if(uUseTex>0.5){ txc=texture(uTex,vUv).rgb; base*=txc*1.55; } base=mix(base,vec3(dot(base,vec3(0.299,0.587,0.114))),0.08); float rim=pow(1.0-max(dot(n,V),0.0),3.0)*0.14; float dist=length(uCam-vWorld); float fog=clamp(1.0-dist/uFogDist,0.05,1.0); vec3 c=base*(uSun*(0.42+0.58*d)+vec3(0.17,0.19,0.26)*hemi)+vec3(spec)*uSun+vec3(1.0,0.95,0.85)*rim*(0.3+0.7*d); c+=uEmissiveColor*uEmissive*txc; c=mix(uFog,c,fog); frag=vec4(c,uTint.a);}";
// 0.9.1 static-batch shaders: same lighting as sceneFS, but per-box data (tint,
// emissive const+night, emissive color, pre-scaled UV) comes from vertex attributes
// baked at build time; uNight scales the night-emissive part per frame.
static const char* batchVS="#version 300 es\nlayout(location=0) in vec3 aPos; layout(location=1) in vec3 aNorm; layout(location=2) in vec2 aUv; layout(location=3) in vec4 aTint; layout(location=4) in vec2 aEmissive; layout(location=5) in vec3 aEmColor; layout(location=6) in float aMat; uniform mat4 uVP; uniform float uNight; out vec3 vNorm; out vec3 vWorld; out vec2 vUv; out vec4 vTint; out float vEmissive; out vec3 vEmColor; out float vMat; void main(){vNorm=aNorm; vWorld=aPos; vUv=aUv; vTint=aTint; vEmissive=aEmissive.x+aEmissive.y*uNight; vEmColor=aEmColor; vMat=aMat; gl_Position=uVP*vec4(aPos,1.0);}";
// 0.9.4 material shading (PBR-ish, cheap): mat 1 glass (fresnel sky tint + sharp spec),
// 2 concrete (rough, low spec), 3 asphalt (procedural puddles: darker + mirror spec,
// coverage grows with uRain), 4 water (animated normal waves, sun glint, night light
// streaks). Plus up to 6 fake dynamic lamp point lights (nearest, set per frame).
static const char* batchFS="#version 300 es\nprecision highp float; in vec3 vNorm; in vec3 vWorld; in vec2 vUv; in vec4 vTint; in float vEmissive; in vec3 vEmColor; in float vMat; uniform vec3 uLight; uniform vec3 uCam; uniform vec3 uFog; uniform vec3 uSun; uniform float uFogDist; uniform sampler2D uTex; uniform float uUseTex; uniform float uTime; uniform float uRain; uniform float uNightF; uniform vec3 uLampPos[6]; uniform float uLampW[6]; uniform int uLampN; out vec4 frag; float hash21(vec2 p){ return fract(sin(dot(p,vec2(127.1,311.7)))*43758.5453); } float vnoise(vec2 p){ vec2 i=floor(p); vec2 f=fract(p); f=f*f*(3.0-2.0*f); return mix(mix(hash21(i),hash21(i+vec2(1,0)),f.x),mix(hash21(i+vec2(0,1)),hash21(i+vec2(1,1)),f.x),f.y); } void main(){vec3 n=normalize(vNorm); vec3 V=normalize(uCam-vWorld); if(vMat>3.5){ n=normalize(n+vec3(sin(vWorld.x*0.35+uTime*1.3)*0.14,0.0,cos(vWorld.z*0.3+uTime*1.1)*0.14)); } vec3 L=normalize(uLight); float d=max(dot(n,L),0.0); vec3 H=normalize(L+V); float ndh=max(dot(n,H),0.0); float spec=pow(ndh,28.0)*0.22; float hemi=0.5+0.5*n.y; vec3 base=vTint.rgb; vec3 txc=vec3(1.0); if(uUseTex>0.5){ txc=texture(uTex,vUv).rgb; base*=txc*1.55; } base=mix(base,vec3(dot(base,vec3(0.299,0.587,0.114))),0.08); float rim=pow(1.0-max(dot(n,V),0.0),3.0)*0.14; vec3 extra=vec3(0.0); if(vMat>0.5&&vMat<1.5){ float fres=pow(1.0-max(dot(n,V),0.0),3.0); spec=pow(ndh,60.0)*1.2; extra+=vec3(0.35,0.5,0.65)*(0.35+0.65*uSun)*fres*0.85; } else if(vMat>1.5&&vMat<2.5){ spec*=0.15; } else if(vMat>2.5&&vMat<3.5){ float pud=smoothstep(0.62-uRain*0.28,0.78-uRain*0.28,vnoise(vWorld.xz*0.08)); base*=1.0-0.45*pud; spec=mix(spec,pow(ndh,80.0)*2.2,pud); } else if(vMat>3.5){ spec=pow(ndh,90.0)*1.6; float streak=pow(0.5+0.5*sin(vWorld.x*2.2+sin(vWorld.z*0.15+uTime*0.7)*2.0),24.0); extra+=vec3(1.0,0.8,0.5)*streak*uNightF*0.4; } float dist=length(uCam-vWorld); float fog=clamp(1.0-dist/uFogDist,0.05,1.0); vec3 c=base*(uSun*(0.42+0.58*d)+vec3(0.17,0.19,0.26)*hemi)+vec3(spec)*uSun+extra+vec3(1.0,0.95,0.85)*rim*(0.3+0.7*d); for(int i=0;i<6;i++){ if(i>=uLampN) break; vec3 Ld=uLampPos[i]-vWorld; float dl=length(Ld); float att=uNightF*uLampW[i]*pow(clamp(1.0-dl/22.0,0.0,1.0),1.6); vec3 lc=(i%2==0)?vec3(1.0,0.8,0.48):vec3(0.82,0.9,1.0); vec3 Ln=Ld/max(dl,0.01); c+=lc*att*max(dot(n,Ln),0.0)*base*0.70; if(uRain>0.5){ vec3 hv=normalize(Ln+V); c+=lc*pow(max(dot(n,hv),0.0),48.0)*att*0.85; } } c+=vEmColor*vEmissive*txc; c=mix(uFog,c,fog); frag=vec4(c,vTint.a);}";
static const char* quadVS="#version 300 es\nlayout(location=0) in vec2 aPos; out vec2 uv; void main(){uv=aPos*0.5+0.5; gl_Position=vec4(aPos,0.0,1.0);}";
static const char* blurFS="#version 300 es\nprecision highp float; in vec2 uv; uniform sampler2D uTex; uniform vec2 uDir; out vec4 frag; void main(){vec3 c=texture(uTex,uv).rgb*0.227; c+=texture(uTex,uv+uDir*1.3846).rgb*0.316; c+=texture(uTex,uv-uDir*1.3846).rgb*0.316; c+=texture(uTex,uv+uDir*3.2308).rgb*0.070; c+=texture(uTex,uv-uDir*3.2308).rgb*0.070; frag=vec4(c,1.0);}";
static const char* blitFS="#version 300 es\nprecision highp float; in vec2 uv; uniform sampler2D uTex; out vec4 frag; void main(){vec3 c=texture(uTex,uv).rgb; float d=distance(uv,vec2(0.5)); c*=1.0-0.28*smoothstep(0.45,0.95,d); frag=vec4(c,1.0);}"; // subtle vignette (0.6)
// 0.9.4 sky (addendum fix): WORLD-FIXED sky. The old shader used screen uv
// directly, so clouds/sun were glued to the lens and rotated WITH the camera
// (user report: "云跟着视角走，像贴在镜头上"). Now each pixel rebuilds its
// world ray from the camera basis; the sun disc sits at the world sun
// direction and clouds live on a world plane at y=190m (ray-plane hit +
// camera-position parallax), drifting slowly in world space.
static const char* skyFS="#version 300 es\nprecision highp float; in vec2 uv; uniform vec3 uTop; uniform vec3 uBot; uniform vec3 uSunDir; uniform vec3 uFwd; uniform vec3 uRight; uniform vec3 uUp; uniform vec3 uCamPos; uniform float uTanFov; uniform float uAspect; uniform float uTime; uniform float uDay; out vec4 frag; float hash(vec2 p){return fract(sin(dot(p,vec2(127.1,311.7)))*43758.5453);} float noise(vec2 p){vec2 i=floor(p),f=fract(p); f=f*f*(3.0-2.0*f); return mix(mix(hash(i),hash(i+vec2(1,0)),f.x),mix(hash(i+vec2(0,1)),hash(i+vec2(1,1)),f.x),f.y);} void main(){vec2 ndc=uv*2.0-1.0; vec3 ray=normalize(uFwd + uRight*(ndc.x*uTanFov*uAspect) + uUp*(ndc.y*uTanFov)); vec3 c=mix(uBot,uTop,pow(clamp(ray.y,0.0,1.0),0.55)); float sd=dot(ray,normalize(uSunDir)); c+=vec3(1.0,0.85,0.55)*smoothstep(0.9993,0.9997,sd)*1.4*uDay; c+=vec3(1.0,0.7,0.4)*pow(max(sd,0.0),24.0)*0.30*uDay; if(ray.y>0.015){ float t=(190.0-uCamPos.y)/ray.y; vec2 cp=(uCamPos.xz+ray.xz*t)*0.004 + vec2(uTime*0.006,uTime*0.0016); float cl=noise(cp)*0.65+noise(cp*2.7)*0.35; float cm=smoothstep(0.42,0.66,cl)*smoothstep(0.015,0.14,ray.y); c=mix(c,vec3(1.0,0.98,0.95)*(0.30+0.70*uDay),cm*0.6);} frag=vec4(c,1.0);}";
static const char* glassFS="#version 300 es\nprecision highp float; in vec2 uv; uniform vec4 uRect; uniform vec4 uColor; uniform float uTime; uniform sampler2D uBlur; uniform float uUseBlur; out vec4 frag;\nfloat sdRoundBox(vec2 p,vec2 b,float r){vec2 q=abs(p)-b+vec2(r); return length(max(q,0.0))+min(max(q.x,q.y),0.0)-r;}\nvoid main(){vec2 p=(uv-uRect.xy)/uRect.zw-0.5; float d=sdRoundBox(p,vec2(0.5),0.14); float aa=fwidth(d)*1.4; float mask=1.0-smoothstep(-aa,aa,d); if(mask<0.01) discard;\nfloat edge=1.0-smoothstep(0.0,0.05,abs(d));\nvec2 refr=normalize(p+vec2(1e-4))*edge*0.012 + vec2(sin(uv.y*40.0+uTime)*0.0015);\nvec3 bg=texture(uBlur,uv+refr).rgb;\nfloat sweep=0.5+0.5*sin((uv.x*2.3+uv.y*1.2)*6.0+uTime*0.45);\nvec3 glassCol=mix(uColor.rgb,bg,0.55)*(0.92+0.08*sweep);\nvec3 col=mix(uColor.rgb*(0.92+0.08*sweep),glassCol,uUseBlur);\nfloat alpha=uColor.a+edge*0.25; frag=vec4(col+vec3(0.22,0.32,0.42)*edge,alpha*mask);}";

// cube with normals+UVs: pos(3)+norm(3)+uv(2), 36 verts (0.6 textured)
static float cubeData[36*8];
static float cylData[12*6*8];
static void buildCyl(){
    const int SEG=12; int o=0;
    auto push=[&](float x,float y,float z,float nx,float ny,float nz,float u,float v){
        cylData[o++]=x;cylData[o++]=y;cylData[o++]=z;cylData[o++]=nx;cylData[o++]=ny;cylData[o++]=nz;cylData[o++]=u;cylData[o++]=v; };
    for(int i=0;i<SEG;i++){
        float a0=i*6.28318f/SEG, a1=(i+1)*6.28318f/SEG;
        float x0=std::cos(a0)*0.5f,z0=std::sin(a0)*0.5f,x1=std::cos(a1)*0.5f,z1=std::sin(a1)*0.5f;
        // side quad (axis = Y)
        push(x0,-0.5f,z0, x0*2,0,z0*2, i/(float)SEG,0); push(x1,-0.5f,z1, x1*2,0,z1*2, (i+1)/(float)SEG,0); push(x1,0.5f,z1, x1*2,0,z1*2, (i+1)/(float)SEG,1);
        push(x0,-0.5f,z0, x0*2,0,z0*2, i/(float)SEG,0); push(x1,0.5f,z1, x1*2,0,z1*2, (i+1)/(float)SEG,1); push(x0,0.5f,z0, x0*2,0,z0*2, i/(float)SEG,1);
        // caps
        push(0,0.5f,0, 0,1,0, 0.5f,0.5f); push(x1,0.5f,z1, 0,1,0, x1+0.5f,z1+0.5f); push(x0,0.5f,z0, 0,1,0, x0+0.5f,z0+0.5f);
        push(0,-0.5f,0, 0,-1,0, 0.5f,0.5f); push(x0,-0.5f,z0, 0,-1,0, x0+0.5f,z0+0.5f); push(x1,-0.5f,z1, 0,-1,0, x1+0.5f,z1+0.5f);
    }
}
// 0.9.5 sphere primitive (user: "太方块了，要有点圆的东西"). Low-poly
// UV sphere: 10 longitude x 7 latitude segments, radius 0.5 (scale = diameter).
static float sphData[10*7*6*8];
static void buildSphere(){
    const int LON=10, LAT=7; int o=0;
    auto push=[&](float x,float y,float z,float u,float v){
        sphData[o++]=x;sphData[o++]=y;sphData[o++]=z;sphData[o++]=x*2;sphData[o++]=y*2;sphData[o++]=z*2;sphData[o++]=u;sphData[o++]=v; };
    auto pt=[&](int i,int j,float& x,float& y,float& z){
        float th=j*3.14159f/LAT, ph=i*6.28318f/LON;
        x=0.5f*std::sin(th)*std::cos(ph); y=0.5f*std::cos(th); z=0.5f*std::sin(th)*std::sin(ph); };
    for(int j=0;j<LAT;j++) for(int i=0;i<LON;i++){
        float x0,y0,z0,x1,y1,z1,x2,y2,z2,x3,y3,z3;
        pt(i,j,x0,y0,z0); pt(i+1,j,x1,y1,z1); pt(i+1,j+1,x2,y2,z2); pt(i,j+1,x3,y3,z3);
        float u0=i/(float)LON, u1=(i+1)/(float)LON, v0=j/(float)LAT, v1=(j+1)/(float)LAT;
        push(x0,y0,z0,u0,v0); push(x2,y2,z2,u1,v1); push(x1,y1,z1,u1,v0);
        push(x0,y0,z0,u0,v0); push(x3,y3,z3,u0,v1); push(x2,y2,z2,u1,v1);
    }
}
static void buildCube(){
    struct F{float n[3]; float v[4][3];};
    F faces[6]={
        {{0,0,1}, {{-.5f,-.5f,.5f},{.5f,-.5f,.5f},{.5f,.5f,.5f},{-.5f,.5f,.5f}}},
        {{0,0,-1},{{.5f,-.5f,-.5f},{-.5f,-.5f,-.5f},{-.5f,.5f,-.5f},{.5f,.5f,-.5f}}},
        {{-1,0,0},{{-.5f,-.5f,-.5f},{-.5f,-.5f,.5f},{-.5f,.5f,.5f},{-.5f,.5f,-.5f}}},
        {{1,0,0}, {{.5f,-.5f,.5f},{.5f,-.5f,-.5f},{.5f,.5f,-.5f},{.5f,.5f,.5f}}},
        {{0,1,0}, {{-.5f,.5f,.5f},{.5f,.5f,.5f},{.5f,.5f,-.5f},{-.5f,.5f,-.5f}}},
        {{0,-1,0},{{-.5f,-.5f,-.5f},{.5f,-.5f,-.5f},{.5f,-.5f,.5f},{-.5f,-.5f,.5f}}},
    };
    int idx[6]={0,1,2,0,2,3};
    float uvs[4][2]={{0,0},{1,0},{1,1},{0,1}};
    int o=0;
    for(auto& f: faces) for(int i=0;i<6;i++){ auto& v=f.v[idx[i]]; auto& uv=uvs[idx[i]]; cubeData[o++]=v[0];cubeData[o++]=v[1];cubeData[o++]=v[2];cubeData[o++]=f.n[0];cubeData[o++]=f.n[1];cubeData[o++]=f.n[2];cubeData[o++]=uv[0];cubeData[o++]=uv[1]; }
}
static const float quadData[]={-1,-1, 1,-1, -1,1, 1,-1, 1,1, -1,1};

void Renderer::setSafeMode(bool on){
    safeMode_ = on;
    if(on){ pendingTier_ = 0; } // force smooth on next GL-thread apply
    LOGE("safeMode=%d", on?1:0);
}
void Renderer::setQuality(int tier){
    // 0.9.1: RECORD ONLY. All GL work (texture/FBO recreation) happens in
    // applyPendingQuality() on the GL thread at the start of render(). The old code
    // deleted/regenerated 19 textures + FBOs inline, and Java calls this from the UI
    // thread (settings sliders / enterWorld) -> GL calls racing the GL thread.
    if(tier<0) tier=0; if(tier>2) tier=2;
    pendingTier_ = tier;
}
void Renderer::applyPendingQuality(){
    if(!ready_) return;
    int wantTier = pendingTier_>=0 ? pendingTier_ : qualityTier_;
    pendingTier_ = -1;
    if(safeMode_) wantTier = 0;
    int wantMsaa = safeMode_ ? 0 : (wantTier==2?4:(wantTier==1?2:0));
    bool tierChanged = wantTier != qualityTier_;
    bool msaaChanged = wantMsaa != msaaSamples_;
    if(!tierChanged && !msaaChanged) return;
    qualityTier_ = wantTier; msaaSamples_ = wantMsaa;
    LOGE("applyQuality tier=%d msaa=%d texSize=%d", qualityTier_, msaaSamples_, texSize_);
    // Texture size follows tier, but only ever DOWNGRADE inline (512->256 regen is the
    // safe direction); upgrades to 512 go through the progressive path in render().
    int wantSize = effectiveTier()==0 ? 256 : (effectiveTier()==2 ? 1024 : 512); // 0.9.9 HD=1024
    if(wantSize < texSize_){
        makeAllTextures(256);
        texSize_ = 256; upgradeIdx_ = 1; upgradeFailed_ = false;
    }
    if(wantSize > texSize_){ upgradeIdx_ = 1; upgradeFailed_ = false; } // 0.9.9: re-run progressive upgrade to new target
    if(width_>0 && height_>0){
        GLuint texs[]={sceneTex_,blurTex_,blurTex2_}; glDeleteTextures(3,texs);
        GLuint fbos[]={sceneFbo_,blurFbo_,blurFbo2_,msaaFbo_}; glDeleteFramebuffers(4,fbos);
        GLuint rbs[]={sceneDepth_,msaaColor_,msaaDepth_}; glDeleteRenderbuffers(3,rbs);
        sceneTex_=blurTex_=blurTex2_=sceneFbo_=blurFbo_=blurFbo2_=msaaFbo_=sceneDepth_=msaaColor_=msaaDepth_=0;
        makeFbos();
    }
}

bool Renderer::makeFbos(){
    auto mkTex=[&](int w,int h,GLuint& tex,GLuint& fbo){
        glGenTextures(1,&tex); glBindTexture(GL_TEXTURE_2D,tex);
        glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,w,h,0,GL_RGBA,GL_UNSIGNED_BYTE,nullptr);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
        glGenFramebuffers(1,&fbo); glBindFramebuffer(GL_FRAMEBUFFER,fbo);
        glFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,tex,0);
    };
    mkTex(width_,height_,sceneTex_,sceneFbo_);
    glGenRenderbuffers(1,&sceneDepth_); glBindRenderbuffer(GL_RENDERBUFFER,sceneDepth_);
    glRenderbufferStorage(GL_RENDERBUFFER,GL_DEPTH_COMPONENT24,width_,height_);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER,GL_DEPTH_ATTACHMENT,GL_RENDERBUFFER,sceneDepth_);
    if(glCheckFramebufferStatus(GL_FRAMEBUFFER)!=GL_FRAMEBUFFER_COMPLETE){LOGE("scene FBO incomplete");return false;}
    // 0.6 MSAA: multisample renderbuffers resolved into sceneTex via blitFramebuffer (fallback: samples=0)
    if(msaaSamples_>0){
        glGenFramebuffers(1,&msaaFbo_); glBindFramebuffer(GL_FRAMEBUFFER,msaaFbo_);
        glGenRenderbuffers(1,&msaaColor_); glBindRenderbuffer(GL_RENDERBUFFER,msaaColor_);
        glRenderbufferStorageMultisample(GL_RENDERBUFFER,msaaSamples_,GL_RGBA8,width_,height_);
        glFramebufferRenderbuffer(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_RENDERBUFFER,msaaColor_);
        glGenRenderbuffers(1,&msaaDepth_); glBindRenderbuffer(GL_RENDERBUFFER,msaaDepth_);
        glRenderbufferStorageMultisample(GL_RENDERBUFFER,msaaSamples_,GL_DEPTH_COMPONENT24,width_,height_);
        glFramebufferRenderbuffer(GL_FRAMEBUFFER,GL_DEPTH_ATTACHMENT,GL_RENDERBUFFER,msaaDepth_);
        if(glCheckFramebufferStatus(GL_FRAMEBUFFER)!=GL_FRAMEBUFFER_COMPLETE){ LOGE("MSAA FBO incomplete, fallback"); msaaSamples_=0; }
    }
    blurW_=std::max(2,width_/2); blurH_=std::max(2,height_/2);
    mkTex(blurW_,blurH_,blurTex_,blurFbo_);
    mkTex(blurW_,blurH_,blurTex2_,blurFbo2_);
    glBindFramebuffer(GL_FRAMEBUFFER,0);
    return true;
}

// 0.9.1: procedural texture pixel generation, parameterized by size. Startup always
// generates 256 (fast, proven in 0.8.1); 512 is a progressive per-frame upgrade.
static void genPixels(int id, int S, unsigned char* px){
    const float K = S/256.0f; // pattern scale so features keep real-world size at 512
    unsigned rng=987654321u + (unsigned)id*7919u; auto rnd=[&](){ rng=rng*1664525u+1013904223u; return (rng>>8)/16777216.0f; };
    auto noise2=[&](int x,int y,float sc){ float v=std::sin(x*0.11f*sc)*std::cos(y*0.13f*sc)+std::sin((x+y)*0.05f*sc); return 0.5f+0.25f*v; };
    for(int y=0;y<S;y++) for(int x=0;x<S;x++){
        float r=0.8f,g=0.8f,b=0.8f; float n=noise2(x,y,1.0f)*0.5f+rnd()*0.5f;
        switch(id){
            case TEX_ASPHALT: { float v=0.32f+n*0.18f; r=g=b=v; int m=(int)(64*K); if((x%m)<2||(y%m)<2){r=g=b=v*0.7f;} float cr=std::sin(x*0.35f/K+std::sin(y*0.11f/K)*4.0f); if(std::abs(cr)<0.06f){r*=0.55f;g*=0.55f;b*=0.55f;} if(((x/(int)(128*K))+(y/(int)(128*K)))%3==0){r*=1.08f;g*=1.08f;b*=1.08f;} break; }
            case TEX_CONCRETE: { float v=0.72f+n*0.2f; r=v; g=v*0.99f; b=v*0.96f; int m=(int)(85*K); if((x%m)<2||(y%m)<2){r*=0.72f;g*=0.72f;b*=0.72f;} float st=noise2(x,y,0.35f); if(st>0.78f){r*=0.82f;g*=0.8f;b*=0.76f;} int fw=(int)(43*K); if((y%fw)<1){r*=0.88f;g*=0.88f;b*=0.88f;} break; }
            case TEX_BRICK: { int bh=(int)(21*K), bw=(int)(64*K); int row=y/bh; int off=(row%2)*(bw/2); bool mortar=((y%bh)<3)||(((x+off)%bw)<3); if(mortar){float mv=0.74f+n*0.1f; r=mv;g=mv*0.96f;b=mv*0.9f;} else {float hv=std::sin(row*37.7f+((x+off)/bw)*17.3f)*437.0f; float bv=0.85f+0.3f*(hv-std::floor(hv)); r=(0.62f+n*0.25f)*bv; g=(0.32f+n*0.12f)*bv; b=(0.24f+n*0.1f)*bv; if((y%bh)==3){r*=0.8f;g*=0.8f;b*=0.8f;}} break; }
            case TEX_PLASTER: { float v=0.82f+n*0.16f; r=v; g=v*0.97f; b=v*0.9f; if(rnd()<0.004f){r*=0.7f;g*=0.7f;b*=0.7f;} float peel=noise2(x,y,0.5f); if(peel>0.8f){r*=0.78f;g*=0.72f;b*=0.62f;} float drip=std::sin(x*0.9f/K); if(drip>0.97f){r*=0.85f;g*=0.85f;b*=0.82f;} break; }
            case TEX_ROOF: { int rh=(int)(28*K), rw=(int)(42*K); int ty=y/rh; bool line=(y%rh)<3; float v=0.5f+n*0.25f; r=v; g=v*0.55f; b=v*0.42f; if(line){r*=0.55f;g*=0.55f;b*=0.55f;} if(((x+ty*(rw/3))%rw)<2){r*=0.78f;g*=0.78f;b*=0.78f;} float arc=std::sin((x%rw)/(float)rw*3.14159f); r*=0.9f+0.15f*arc; g*=0.9f+0.15f*arc; b*=0.9f+0.15f*arc; break; }
            case TEX_GRASS: { r=0.3f+n*0.25f; g=0.62f+n*0.3f; b=0.24f+n*0.18f; float blade=std::sin(x*2.2f/K+y*1.7f/K); if(blade>0.8f){g*=1.12f;} float patch=noise2(x,y,0.3f); if(patch<0.3f){r*=1.15f;g*=0.9f;b*=0.9f;} break; }
            case TEX_WOOD: { float grain=0.5f+0.5f*std::sin(y*0.55f/K+std::sin(x*0.05f/K)*3.0f); r=0.55f+grain*0.25f; g=0.38f+grain*0.16f; b=0.22f+grain*0.1f; int ph=(int)(64*K); if((y%ph)<3){r*=0.6f;g*=0.6f;b*=0.6f;} float knot=noise2(x,y,0.8f); if(knot>0.86f){r*=0.7f;g*=0.65f;b*=0.6f;} break; }
            case TEX_METAL: { float v=0.62f+n*0.22f; r=v*0.95f; g=v; b=v*1.05f; int m=(int)(52*K); if((x%m)<2){r*=0.7f;g*=0.7f;b*=0.7f;} if((x%m)==m/2&&(y%m)==m/2){r=g=b=0.35f;} float rust=noise2(x,y,0.45f); if(rust>0.8f){r=r*0.6f+0.35f; g*=0.55f; b*=0.45f;} float streak=std::sin(x*1.3f/K); if(streak>0.96f){r*=1.05f;g*=0.8f;b*=0.7f;} break; }
            case TEX_SAND: { r=0.86f+n*0.12f; g=0.76f+n*0.1f; b=0.55f+n*0.08f; if(rnd()<0.01f){r*=0.85f;g*=0.85f;b*=0.85f;} break; }
            case TEX_DIRT: { r=0.45f+n*0.2f; g=0.34f+n*0.15f; b=0.22f+n*0.1f; float clod=noise2(x,y,0.9f); if(clod>0.75f){r*=0.8f;g*=0.78f;b*=0.75f;} if(rnd()<0.008f){r*=1.2f;g*=1.15f;b*=1.1f;} break; }
            case TEX_TILE: { int tw=(int)(26*K), th=(int)(26*K); bool grout=((x%tw)<2)||((y%th)<2); if(grout){r=0.72f;g=0.74f;b=0.72f;} else {float hv=std::sin((x/tw)*12.9f+(y/th)*78.2f)*437.0f; float tv=0.88f+0.14f*(hv-std::floor(hv)); r=0.82f*tv; g=0.88f*tv; b=0.86f*tv; float sheen=std::sin((x+y)*0.08f/K); r*=0.96f+0.06f*sheen; g*=0.96f+0.06f*sheen; b*=0.96f+0.06f*sheen;} break; }
            default: break;
        }
        // 0.9.7 painterly hand-drawn look + fineness （细腻感）: soft brush blotches
        // (low-frequency), fine grain (high-frequency), gentle warm desaturation.
        // Style reference only: hand-painted low-poly packs (Kenney/Quaternius)
        // and open-source survival-game outdoor palettes; all pixels procedural.
        { float brush=noise2(x,y,0.16f)*0.6f+noise2(x,y,0.55f)*0.4f;
          float fine=noise2(x,y,2.6f);
          float m=0.92f+0.13f*brush+0.05f*(fine-0.5f); r*=m; g*=m; b*=m;
          float lum=0.299f*r+0.587f*g+0.114f*b;
          r=lerpf(r,lum,0.10f)*1.03f; g=lerpf(g,lum,0.10f); b=lerpf(b,lum,0.10f)*0.96f; }
        int o=(y*S+x)*4; auto cl=[](float v){ return (unsigned char)std::max(0.0f,std::min(255.0f,v*255)); };
        px[o]=cl(r); px[o+1]=cl(g); px[o+2]=cl(b); px[o+3]=255;
    }
}
void Renderer::makeTexture(int id, int S){
    if(id<=TEX_NONE||id>=TEX_COUNT) return;
    static unsigned char px[1024*1024*4]; // 0.9.9: HD tier 1024 textures
    genPixels(id, S, px);
    if(tex_[id]){ glDeleteTextures(1,&tex_[id]); tex_[id]=0; }
    glGenTextures(1,&tex_[id]); glBindTexture(GL_TEXTURE_2D,tex_[id]);
    glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,S,S,0,GL_RGBA,GL_UNSIGNED_BYTE,px);
    glGenerateMipmap(GL_TEXTURE_2D);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_REPEAT);
    // anisotropy if available (GLES3: glGetString(GL_EXTENSIONS) may return null -> guarded)
    const char* ext=(const char*)glGetString(GL_EXTENSIONS);
    if(ext && std::strstr(ext,"texture_filter_anisotropic")){
        GLfloat maxA=1; glGetFloatv(0x84FF,&maxA); // GL_MAX_TEXTURE_MAX_ANISOTROPY_EXT
        glTexParameterf(GL_TEXTURE_2D,0x84FE,std::min(8.0f,maxA)); // GL_TEXTURE_MAX_ANISOTROPY_EXT
    }
    GLenum err=glGetError();
    if(err!=GL_NO_ERROR) LOGE("makeTexture id=%d S=%d glError=0x%x", id, S, err);
}
void Renderer::makeAllTextures(int S){
    for(int id=1;id<=TEX_TILE;id++) makeTexture(id, S);
    LOGE("textures generated size=%d count=%d", S, (int)TEX_TILE);
}
void Renderer::uploadSigns(){
    // 0.9 Chinese neon sign textures (generated header, original text rendering)
    for(int i=0;i<SIGN_COUNT;i++){
        int id=TEX_SIGN0+i;
        if(id>=TEX_COUNT) break;
        if(tex_[id]){ glDeleteTextures(1,&tex_[id]); tex_[id]=0; }
        glGenTextures(1,&tex_[id]); glBindTexture(GL_TEXTURE_2D,tex_[id]);
        glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,SIGN_W,SIGN_H,0,GL_RGBA,GL_UNSIGNED_BYTE,SIGN_DATA[i]);
        glGenerateMipmap(GL_TEXTURE_2D);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
    }
    GLenum err=glGetError();
    if(err!=GL_NO_ERROR) LOGE("uploadSigns glError=0x%x", err);
}
void Renderer::upgradeOneTexture(){
    // Progressive 256 -> 512 upgrade (balanced/hd, never in safe mode). One texture
    // per frame so startup never blocks; any GL error aborts the upgrade permanently.
    int target = effectiveTier()==2 ? 1024 : 512; // 0.9.9: HD tier upgrades to 1024
    if(safeMode_ || upgradeFailed_ || effectiveTier()==0 || texSize_>=target) return;
    if(upgradeIdx_<=0) upgradeIdx_=1;
    if(upgradeIdx_>TEX_TILE){ texSize_=target; LOGE("%d texture upgrade complete", target); return; }
    int id=upgradeIdx_++;
    makeTexture(id, target);
    if(glGetError()!=GL_NO_ERROR){ upgradeFailed_=true; LOGE("texture upgrade aborted at id=%d, keeping current size for the rest", id); }
}

bool Renderer::initGL(int width, int height){
    // GLSurfaceView (Java) owns EGL context in merged build; context is current here.
    // 0.9.1: nativeInit is called from onSurfaceCreated, which fires for EVERY new
    // EGL context (including after context loss on pause). The old early-return
    // (ready_ -> resize) kept stale GL handles from a dead context. Always do a full
    // GL init here; handles are simply reset (no glDelete on a dead context).
    LOGE("initGL begin %dx%d safeMode=%d", width, height, safeMode_?1:0);
    sceneProg_=blurProg_=glassProg_=blitProg_=skyProg_=batchProg_=0;
    batches_.clear(); batchBuilt_=false; batchFailed_=false;
    cubeVao_=cubeVbo_=quadVao_=quadVbo_=cylVao_=cylVbo_=0; rboxVao_=rboxVbo_=0; rboxCount_=0; // 0.9.7
    sceneFbo_=sceneTex_=sceneDepth_=msaaFbo_=msaaColor_=msaaDepth_=0;
    blurFbo_=blurTex_=blurFbo2_=blurTex2_=0;
    for(int i=0;i<TEX_COUNT;i++) tex_[i]=0;
    ready_=false; frameCount_=0; upgradeIdx_=1; upgradeFailed_=false; texSize_=256;
    msaaSamples_ = safeMode_ ? 0 : (qualityTier_==2?4:(qualityTier_==1?2:0));
    sceneProg_=program(sceneVS,sceneFS); blurProg_=program(quadVS,blurFS);
    glassProg_=program(quadVS,glassFS); blitProg_=program(quadVS,blitFS); skyProg_=program(quadVS,skyFS);
    batchProg_=program(batchVS,batchFS);
    if(!batchProg_){ batchFailed_=true; LOGE("batch program failed, per-box fallback"); }
    if(!sceneProg_||!blurProg_||!glassProg_||!blitProg_||!skyProg_){ LOGE("initGL shader program failed"); return false; }
    LOGE("initGL programs ok");
    uMvp_=glGetUniformLocation(sceneProg_,"uMVP"); uTint_=glGetUniformLocation(sceneProg_,"uTint"); uLight_=glGetUniformLocation(sceneProg_,"uLight");
    uModel_=glGetUniformLocation(sceneProg_,"uModel"); uFog_=glGetUniformLocation(sceneProg_,"uFog");
    uSun_=glGetUniformLocation(sceneProg_,"uSun"); uCam_=glGetUniformLocation(sceneProg_,"uCam");
    uUvScale_=glGetUniformLocation(sceneProg_,"uUvScale"); uEmissive_=glGetUniformLocation(sceneProg_,"uEmissive"); uFogDist_=glGetUniformLocation(sceneProg_,"uFogDist");
    uEmissiveColor_=glGetUniformLocation(sceneProg_,"uEmissiveColor"); uUseTex_=glGetUniformLocation(sceneProg_,"uUseTex");
    uTex_=glGetUniformLocation(sceneProg_,"uTex");
    if(batchProg_){ bVP_=glGetUniformLocation(batchProg_,"uVP"); bLight_=glGetUniformLocation(batchProg_,"uLight");
        bCam_=glGetUniformLocation(batchProg_,"uCam"); bFog_=glGetUniformLocation(batchProg_,"uFog");
        bSun_=glGetUniformLocation(batchProg_,"uSun"); bTex_=glGetUniformLocation(batchProg_,"uTex");
        bUseTex_=glGetUniformLocation(batchProg_,"uUseTex"); bNight_=glGetUniformLocation(batchProg_,"uNight"); bFogDist_=glGetUniformLocation(batchProg_,"uFogDist");
        bTime_=glGetUniformLocation(batchProg_,"uTime"); bRain_=glGetUniformLocation(batchProg_,"uRain");
        bNightF_=glGetUniformLocation(batchProg_,"uNightF"); bLampPos_=glGetUniformLocation(batchProg_,"uLampPos[0]");
        bLampW_=glGetUniformLocation(batchProg_,"uLampW[0]"); // 0.9.5 fade weights
        bLampN_=glGetUniformLocation(batchProg_,"uLampN"); }
    buildCube(); buildCyl(); buildSphere();
    { std::vector<float> rb; genRoundedBox(rb, 0.07f, 0.07f, 0.07f, 3) /* 0.9.9: near-cubic, small bevel only (user: 方块太圆了) */; rboxCount_=(int)(rb.size()/8);
      glGenVertexArrays(1,&rboxVao_); glBindVertexArray(rboxVao_);
      glGenBuffers(1,&rboxVbo_); glBindBuffer(GL_ARRAY_BUFFER,rboxVbo_);
      glBufferData(GL_ARRAY_BUFFER,(GLsizeiptr)(rb.size()*sizeof(float)),rb.data(),GL_STATIC_DRAW);
      glEnableVertexAttribArray(0); glVertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,8*sizeof(float),(void*)0);
      glEnableVertexAttribArray(1); glVertexAttribPointer(1,3,GL_FLOAT,GL_FALSE,8*sizeof(float),(void*)(3*sizeof(float)));
      glEnableVertexAttribArray(2); glVertexAttribPointer(2,2,GL_FLOAT,GL_FALSE,8*sizeof(float),(void*)(6*sizeof(float))); } // 0.9.7 rounded box
    makeAllTextures(256); // 0.9.1: startup-safe size; 512 upgrades progressively in render()
    uploadSigns();
    LOGE("initGL textures ok (256)");
    glGenVertexArrays(1,&cubeVao_); glBindVertexArray(cubeVao_);
    glGenBuffers(1,&cubeVbo_); glBindBuffer(GL_ARRAY_BUFFER,cubeVbo_);
    glBufferData(GL_ARRAY_BUFFER,sizeof(cubeData),cubeData,GL_STATIC_DRAW);
    glEnableVertexAttribArray(0); glVertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,8*sizeof(float),(void*)0);
    glEnableVertexAttribArray(1); glVertexAttribPointer(1,3,GL_FLOAT,GL_FALSE,8*sizeof(float),(void*)(3*sizeof(float)));
    glEnableVertexAttribArray(2); glVertexAttribPointer(2,2,GL_FLOAT,GL_FALSE,8*sizeof(float),(void*)(6*sizeof(float)));
    glGenVertexArrays(1,&cylVao_); glBindVertexArray(cylVao_);
    glGenBuffers(1,&cylVbo_); glBindBuffer(GL_ARRAY_BUFFER,cylVbo_);
    glBufferData(GL_ARRAY_BUFFER,sizeof(cylData),cylData,GL_STATIC_DRAW);
    glEnableVertexAttribArray(0); glVertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,8*sizeof(float),(void*)0);
    glEnableVertexAttribArray(1); glVertexAttribPointer(1,3,GL_FLOAT,GL_FALSE,8*sizeof(float),(void*)(3*sizeof(float)));
    glEnableVertexAttribArray(2); glVertexAttribPointer(2,2,GL_FLOAT,GL_FALSE,8*sizeof(float),(void*)(6*sizeof(float)));
    glGenVertexArrays(1,&sphVao_); glBindVertexArray(sphVao_);
    glGenBuffers(1,&sphVbo_); glBindBuffer(GL_ARRAY_BUFFER,sphVbo_);
    glBufferData(GL_ARRAY_BUFFER,sizeof(sphData),sphData,GL_STATIC_DRAW);
    glEnableVertexAttribArray(0); glVertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,8*sizeof(float),(void*)0);
    glEnableVertexAttribArray(1); glVertexAttribPointer(1,3,GL_FLOAT,GL_FALSE,8*sizeof(float),(void*)(3*sizeof(float)));
    glEnableVertexAttribArray(2); glVertexAttribPointer(2,2,GL_FLOAT,GL_FALSE,8*sizeof(float),(void*)(6*sizeof(float)));
    glGenVertexArrays(1,&quadVao_); glBindVertexArray(quadVao_);
    glGenBuffers(1,&quadVbo_); glBindBuffer(GL_ARRAY_BUFFER,quadVbo_);
    glBufferData(GL_ARRAY_BUFFER,sizeof(quadData),quadData,GL_STATIC_DRAW);
    glEnableVertexAttribArray(0); glVertexAttribPointer(0,2,GL_FLOAT,GL_FALSE,0,nullptr);
    width_=width; height_=height;
    if(width_>0&&height_>0&&!makeFbos()){ LOGE("initGL FBO failed"); return false; }
    LOGE("initGL FBO ok msaa=%d", msaaSamples_);
    glViewport(0,0,width_,height_); glEnable(GL_DEPTH_TEST);
    ready_=true; LOGE("initGL ready");
    return true;
}

void Renderer::resize(int w,int h){
    if(w==width_&&h==height_) return; width_=w; height_=h;
    if(!ready_) return;
    // recreate FBOs at new size
    GLuint objs[]={sceneTex_,blurTex_,blurTex2_}; glDeleteTextures(3,objs);
    GLuint fbos[]={sceneFbo_,blurFbo_,blurFbo2_,msaaFbo_}; glDeleteFramebuffers(4,fbos);
    GLuint rbs[]={sceneDepth_,msaaColor_,msaaDepth_}; glDeleteRenderbuffers(3,rbs);
    msaaFbo_=msaaColor_=msaaDepth_=0;
    makeFbos(); glViewport(0,0,w,h);
}
static float gFog[3]={0.55f,0.68f,0.82f};
static float gFogDist=900.0f; // 0.9.5 rain fog distance
static float gSun[3]={1,1,1}; static float gSunDir[3]={0.4f,0.85f,0.35f};
static float gTime=0; static float gNight=0; // 0 day .. 1 night (0.8 emissive windows)
void Renderer::drawBox(const Mat4& vp, const Mat4& model, const float* tint){ drawBoxTex(vp,model,tint,TEX_NONE,1.0f); }
void Renderer::drawBoxTex(const Mat4& vp, const Mat4& model, const float* tint, int tex, float uvScale){
    drawBoxE(vp,model,tint,tex,uvScale,0.0f,tint);
}
void Renderer::drawBoxE(const Mat4& vp, const Mat4& model, const float* tint, int tex, float uvScale, float emissive, const float* emColor){
    Mat4 mvp = vp * model;
    glUseProgram(sceneProg_);
    glUniformMatrix4fv(uMvp_,1,GL_FALSE,mvp.m);
    glUniformMatrix4fv(uModel_,1,GL_FALSE,model.m);
    glUniform4fv(uTint_,1,tint);
    glUniform3f(uLight_,gSunDir[0],gSunDir[1],gSunDir[2]);
    glUniform3f(uFog_,gFog[0],gFog[1],gFog[2]); glUniform1f(uFogDist_,gFogDist);
    glUniform3f(uSun_,gSun[0],gSun[1],gSun[2]);
    glUniform1f(uUvScale_,uvScale);
    glUniform1f(uEmissive_,emissive);
    glUniform3f(uEmissiveColor_,emColor[0],emColor[1],emColor[2]);
    bool useTex = tex>TEX_NONE && tex<TEX_COUNT && tex_[tex]!=0;
    glUniform1f(uUseTex_,useTex?1.0f:0.0f);
    glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D,useTex?tex_[tex]:0);
    glUniform1i(uTex_,0);
    // 0.9.7: rounded/beveled box for ordinary objects (cars, props, gun parts,
    // character parts); sharp cube kept for huge planes/beams (scale>=30m would
    // cut giant corners) and for sign textures (text must not distort).
    { float sx=std::sqrt(model.m[0]*model.m[0]+model.m[1]*model.m[1]+model.m[2]*model.m[2]);
      float sy=std::sqrt(model.m[4]*model.m[4]+model.m[5]*model.m[5]+model.m[6]*model.m[6]);
      float sz=std::sqrt(model.m[8]*model.m[8]+model.m[9]*model.m[9]+model.m[10]*model.m[10]);
      float mx=std::max(sx,std::max(sy,sz));
      bool useRound = rboxVao_!=0 && mx<30.0f && tex<TEX_SIGN0;
      glBindVertexArray(useRound?rboxVao_:cubeVao_);
      glDrawArrays(GL_TRIANGLES,0,useRound?rboxCount_:36); }
}
void Renderer::drawCyl(const Mat4& vp, const Mat4& model, const float* tint, int tex){
    drawCylE(vp, model, tint, tex, 0.0f, tint);
}
void Renderer::drawCylE(const Mat4& vp, const Mat4& model, const float* tint, int tex, float emissive, const float* emColor){
    Mat4 mvp = vp * model;
    glUseProgram(sceneProg_);
    glUniformMatrix4fv(uMvp_,1,GL_FALSE,mvp.m);
    glUniformMatrix4fv(uModel_,1,GL_FALSE,model.m);
    glUniform4fv(uTint_,1,tint);
    glUniform3f(uLight_,gSunDir[0],gSunDir[1],gSunDir[2]);
    glUniform3f(uFog_,gFog[0],gFog[1],gFog[2]); glUniform1f(uFogDist_,gFogDist);
    glUniform3f(uSun_,gSun[0],gSun[1],gSun[2]);
    glUniform1f(uUvScale_,1.0f);
    glUniform1f(uEmissive_,emissive);
    glUniform3f(uEmissiveColor_,emColor[0],emColor[1],emColor[2]);
    bool useTex = tex>TEX_NONE && tex<TEX_COUNT && tex_[tex]!=0;
    glUniform1f(uUseTex_,useTex?1.0f:0.0f);
    glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D,useTex?tex_[tex]:0);
    glUniform1i(uTex_,0);
    glBindVertexArray(cylVao_);
    glDrawArrays(GL_TRIANGLES,0,12*12);
}
void Renderer::drawSphere(const Mat4& vp, const Mat4& model, const float* tint, int tex){
    drawSphereE(vp, model, tint, tex, 0.0f, tint);
}
void Renderer::drawSphereE(const Mat4& vp, const Mat4& model, const float* tint, int tex, float emissive, const float* emColor){
    Mat4 mvp = vp * model;
    glUseProgram(sceneProg_);
    glUniformMatrix4fv(uMvp_,1,GL_FALSE,mvp.m);
    glUniformMatrix4fv(uModel_,1,GL_FALSE,model.m);
    glUniform4fv(uTint_,1,tint);
    glUniform3f(uLight_,gSunDir[0],gSunDir[1],gSunDir[2]);
    glUniform3f(uFog_,gFog[0],gFog[1],gFog[2]); glUniform1f(uFogDist_,gFogDist);
    glUniform3f(uSun_,gSun[0],gSun[1],gSun[2]);
    glUniform1f(uUvScale_,1.0f);
    glUniform1f(uEmissive_,emissive);
    glUniform3f(uEmissiveColor_,emColor[0],emColor[1],emColor[2]);
    bool useTex = tex>TEX_NONE && tex<TEX_COUNT && tex_[tex]!=0;
    glUniform1f(uUseTex_,useTex?1.0f:0.0f);
    glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D,useTex?tex_[tex]:0);
    glUniform1i(uTex_,0);
    glBindVertexArray(sphVao_);
    glDrawArrays(GL_TRIANGLES,0,10*7*6);
}
void Renderer::blit(GLuint tex){
    glUseProgram(blitProg_); glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D,tex);
    glUniform1i(glGetUniformLocation(blitProg_,"uTex"),0);
    glBindVertexArray(quadVao_); glDrawArrays(GL_TRIANGLES,0,6);
}
void Renderer::blurPass(GLuint src, GLuint dstFbo, int w, int h, float dx, float dy){
    glBindFramebuffer(GL_FRAMEBUFFER,dstFbo); glViewport(0,0,w,h);
    glUseProgram(blurProg_); glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D,src);
    glUniform1i(glGetUniformLocation(blurProg_,"uTex"),0);
    glUniform2f(glGetUniformLocation(blurProg_,"uDir"),dx,dy);
    glBindVertexArray(quadVao_); glDrawArrays(GL_TRIANGLES,0,6);
}
void Renderer::drawGlass(float x,float y,float w,float h,float r,float g,float b,float a,float t,bool blur){
    glUseProgram(glassProg_);
    glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D,blurTex2_);
    glUniform1i(glGetUniformLocation(glassProg_,"uBlur"),0);
    glUniform1f(glGetUniformLocation(glassProg_,"uUseBlur"),blur?1.0f:0.0f);
    glUniform4f(glGetUniformLocation(glassProg_,"uRect"),x,y,w,h);
    glUniform4f(glGetUniformLocation(glassProg_,"uColor"),r,g,b,a);
    glUniform1f(glGetUniformLocation(glassProg_,"uTime"),t);
    glBindVertexArray(quadVao_); glDrawArrays(GL_TRIANGLES,0,6);
}
void Renderer::drawVehicle(const Mat4& vp, const Vehicle& c){
    // 0.9 HK vehicles: double-decker tram （叮叮车）, double-decker bus, Star-Ferry-style boat.
    // All original box models; tram/ferry run as traffic vehicles in World::update.
    if(c.type=="tram"||c.type=="bus"||c.type=="ferry"){
        // 0.9.4 suspension attitude (ferry gets a gentle bob from suspY spring)
        Mat4 base = Mat4::translation(c.pos) * Mat4::rotationY(c.yaw) * Mat4::rotationX(c.suspPitch) * Mat4::rotationZ(c.suspRoll);
        float body[4]={c.color[0],c.color[1],c.color[2],1};
        float dark[4]={0.08f,0.08f,0.1f,1}; float glassC[4]={0.5f,0.75f,0.9f,1}; float white[4]={0.94f,0.94f,0.92f,1};
        if(c.type=="ferry"){
            drawBox(vp, base*Mat4::translation(0,0.8f,0)*Mat4::scale(6.0f,1.6f,16.0f), white); // hull
            float green[4]={0.1f,0.45f,0.3f,1};
            drawBox(vp, base*Mat4::translation(0,0.25f,0)*Mat4::scale(6.2f,0.5f,16.2f), green); // waterline band
            drawBox(vp, base*Mat4::translation(0,2.2f,0)*Mat4::scale(5.4f,1.4f,13.0f), white); // lower deck
            drawBox(vp, base*Mat4::translation(0,3.6f,0)*Mat4::scale(5.0f,1.3f,11.0f), white); // upper deck
            drawBox(vp, base*Mat4::translation(0,4.4f,0)*Mat4::scale(5.4f,0.25f,12.0f), green); // roof
            for(int i=-2;i<=2;i++){ drawBox(vp, base*Mat4::translation(-2.75f,2.3f,i*2.4f)*Mat4::scale(0.08f,0.7f,1.4f), glassC);
                                   drawBox(vp, base*Mat4::translation(2.75f,2.3f,i*2.4f)*Mat4::scale(0.08f,0.7f,1.4f), glassC);
                                   drawBox(vp, base*Mat4::translation(-2.55f,3.7f,i*2.2f)*Mat4::scale(0.08f,0.6f,1.2f), glassC);
                                   drawBox(vp, base*Mat4::translation(2.55f,3.7f,i*2.2f)*Mat4::scale(0.08f,0.6f,1.2f), glassC); }
            drawBox(vp, base*Mat4::translation(0,5.1f,-3.5f)*Mat4::scale(0.9f,1.2f,0.9f), dark); // funnel
            drawBox(vp, base*Mat4::translation(0,4.9f,4.5f)*Mat4::scale(0.12f,1.6f,0.12f), dark); // mast
            // 0.9.3 wake: foam V behind the stern + bow foam ellipse (flat, cheap)
            { float foam[4]={0.92f,0.96f,1.0f,1};
              float dir = c.speed>=0?1.0f:-1.0f; (void)dir;
              drawBox(vp, base*Mat4::translation(-2.2f,0.1f,-10.5f)*Mat4::rotationY(0.35f)*Mat4::scale(0.7f,0.03f,6.0f), foam);
              drawBox(vp, base*Mat4::translation(2.2f,0.1f,-10.5f)*Mat4::rotationY(-0.35f)*Mat4::scale(0.7f,0.03f,6.0f), foam);
              drawCyl(vp, base*Mat4::translation(0,0.1f,8.6f)*Mat4::scale(5.5f,0.03f,2.2f), foam, TEX_NONE); }
            return;
        }
        bool tram = c.type=="tram";
        float len = tram?9.0f:10.5f, wid = tram?2.3f:2.5f;
        drawBoxTex(vp, base*Mat4::translation(0,1.15f,0)*Mat4::scale(wid,1.5f,len), body, TEX_METAL, 2.0f); // lower deck
        drawBoxTex(vp, base*Mat4::translation(0,2.75f,0)*Mat4::scale(wid,1.45f,len), body, TEX_METAL, 2.0f); // upper deck
        drawBox(vp, base*Mat4::translation(0,3.55f,0)*Mat4::scale(wid*0.92f,0.18f,len*0.96f), white); // roof
        for(int i=0;i<5;i++){ float zz=-len/2+1.2f+i*(len-2.4f)/4.0f;
            drawBox(vp, base*Mat4::translation(-wid/2-0.02f,1.35f,zz)*Mat4::scale(0.06f,0.8f,1.3f), glassC);
            drawBox(vp, base*Mat4::translation(wid/2+0.02f,1.35f,zz)*Mat4::scale(0.06f,0.8f,1.3f), glassC);
            drawBox(vp, base*Mat4::translation(-wid/2-0.02f,2.95f,zz)*Mat4::scale(0.06f,0.75f,1.3f), glassC);
            drawBox(vp, base*Mat4::translation(wid/2+0.02f,2.95f,zz)*Mat4::scale(0.06f,0.75f,1.3f), glassC); }
        drawBox(vp, base*Mat4::translation(0,2.05f,0)*Mat4::scale(wid+0.06f,0.22f,len), white); // between-decks band
        // 0.9.3 polish: route sign (front top), side stripe, entrance door outline, mirrors
        drawBox(vp, base*Mat4::translation(0,3.15f,len/2+0.03f)*Mat4::scale(wid*0.55f,0.42f,0.06f), white);
        drawBox(vp, base*Mat4::translation(0,3.15f,len/2+0.07f)*Mat4::scale(wid*0.45f,0.26f,0.03f), dark);
        drawBox(vp, base*Mat4::translation(-wid/2-0.02f,0.62f,0)*Mat4::scale(0.05f,0.3f,len*0.96f), white);
        drawBox(vp, base*Mat4::translation(wid/2+0.02f,0.62f,0)*Mat4::scale(0.05f,0.3f,len*0.96f), white);
        drawBox(vp, base*Mat4::translation(wid/2+0.02f,1.1f,len/2-1.6f)*Mat4::scale(0.05f,1.9f,1.1f), glassC); // entrance door glass
        drawBox(vp, base*Mat4::translation(-wid/2-0.12f,1.6f,len/2-0.3f)*Mat4::scale(0.08f,0.3f,0.18f), dark); // mirrors
        drawBox(vp, base*Mat4::translation(wid/2+0.12f,1.6f,len/2-0.3f)*Mat4::scale(0.08f,0.3f,0.18f), dark);
        if(tram){ drawBox(vp, base*Mat4::translation(0,3.9f,0)*Mat4::rotationZ(0.5f)*Mat4::scale(0.08f,1.1f,0.08f), dark); // trolley pole
                  drawBox(vp, base*Mat4::translation(0,4.35f,0.25f)*Mat4::scale(0.7f,0.06f,0.3f), dark); }
        float wz2[2]={len/2-1.4f,-len/2+1.4f};
        for(int i=0;i<2;i++) for(int sx=-1;sx<=1;sx+=2)
            drawCyl(vp, base*Mat4::translation(sx*(wid/2-0.1f),0.4f,wz2[i])*Mat4::rotationZ(1.5708f)*Mat4::rotationY(c.wheelRot)*Mat4::scale(0.8f,0.25f,0.8f), dark, TEX_METAL);
        if(c.headlights){ float hl[4]={1.7f,1.6f,1.05f,1};
            drawBox(vp, base*Mat4::translation(-wid/4,0.8f,len/2+0.03f)*Mat4::scale(0.4f,0.25f,0.06f), hl);
            drawBox(vp, base*Mat4::translation(wid/4,0.8f,len/2+0.03f)*Mat4::scale(0.4f,0.25f,0.06f), hl); }
        return;
    }
    bool moto = c.type=="moto";
    // 0.9.4: suspension pitch (accel/brake dive) + roll (cornering) + bounce
    // height via pos.y (Engine ground-follows). Moto lean adds to roll.
    Mat4 base = Mat4::translation(c.pos) * Mat4::rotationY(c.yaw) * Mat4::rotationX(c.suspPitch) * Mat4::rotationZ(c.suspRoll + (moto? -c.steerVis*0.7f : 0.0f));
    float body[4]={c.color[0],c.color[1],c.color[2],1};
    float dark[4]={0.08f,0.08f,0.1f,1};
    // 0.9.3 glass: fresnel-ish sky tint — bright sky-blue by day, dark warm at night
    float glassC[4]={0.5f-0.3f*gNight, 0.75f-0.42f*gNight, 0.9f-0.5f*gNight, 1};
    if(moto){
        drawBox(vp, base*Mat4::translation(0,0.55f,0)*Mat4::scale(0.35f,0.4f,1.9f), body);
        drawBox(vp, base*Mat4::translation(0,0.85f,-0.25f)*Mat4::scale(0.3f,0.18f,0.7f), dark);
        drawCyl(vp, base*Mat4::translation(0,0.32f,0.85f)*Mat4::rotationZ(1.5708f)*Mat4::rotationY(c.wheelRot)*Mat4::scale(0.64f,0.12f,0.64f), dark, TEX_METAL);
        drawCyl(vp, base*Mat4::translation(0,0.32f,-0.85f)*Mat4::rotationZ(1.5708f)*Mat4::rotationY(c.wheelRot)*Mat4::scale(0.64f,0.12f,0.64f), dark, TEX_METAL);
        if(c.headlights){ float hl[4]={1.6f,1.5f,1.0f,1}; drawBox(vp, base*Mat4::translation(0,0.7f,1.0f)*Mat4::scale(0.22f,0.18f,0.06f), hl);
            // 0.9.3: light pools are flat ELLIPSES (cylinder), not hard rectangles.
            // The old box pools showed as a bright red slab on the grass in the
            // 0.9.2 screenshot ("车下面这东西我有点不知道是啥").
            float pool[4]={0.42f,0.37f,0.25f,1}; float warm[4]={1.0f,0.85f,0.55f,1};
            drawCylE(vp, base*Mat4::translation(0,0.12f,3.2f)*Mat4::scale(1.7f,0.02f,4.6f), pool, TEX_NONE, 0.13f, warm); }
        return;
    }
    float len = c.type=="pickup"?4.6f:4.2f;
    float chrome[4]={0.75f,0.78f,0.82f,1}; float plate[4]={0.92f,0.92f,0.9f,1};
    drawBoxTex(vp, base*Mat4::translation(0,0.55f,0)*Mat4::scale(1.8f,0.65f,len), body, TEX_METAL, 2.0f);
    drawBoxTex(vp, base*Mat4::translation(0,0.95f,0.15f)*Mat4::scale(1.7f,0.18f,len*0.92f), body, TEX_METAL, 2.0f); // shoulder line
    float roofY = 1.36f; // 0.8: set per cabin height below (pickup keeps default)
    if(c.type=="pickup"){
        drawBox(vp, base*Mat4::translation(0,1.05f,0.9f)*Mat4::scale(1.6f,0.55f,1.3f), glassC); // cab front
        drawBox(vp, base*Mat4::translation(-0.82f,0.85f,-1.2f)*Mat4::scale(0.1f,0.55f,1.9f), body); // bed walls
        drawBox(vp, base*Mat4::translation(0.82f,0.85f,-1.2f)*Mat4::scale(0.1f,0.55f,1.9f), body);
        drawBox(vp, base*Mat4::translation(0,0.85f,-2.15f)*Mat4::scale(1.7f,0.55f,0.1f), body);
        drawBox(vp, base*Mat4::translation(0,0.62f,-1.2f)*Mat4::scale(1.55f,0.08f,1.9f), dark); // bed floor
    } else {
        // 0.8: per-type cabin height (SUV tall, sedan low) + sloped windshield/rear glass
        float cabH = c.type=="suv"?0.68f:(c.type=="sedan"?0.48f:0.55f);
        float cabY = 0.92f+cabH/2; roofY = 0.92f+cabH+0.04f;
        drawBox(vp, base*Mat4::translation(0,cabY,-0.2f)*Mat4::scale(1.6f,cabH,2.0f), glassC); // cabin glass
        drawBox(vp, base*Mat4::translation(0,roofY,-0.2f)*Mat4::scale(1.5f,0.08f,1.8f), body); // roof
        drawBox(vp, base*Mat4::translation(-0.82f,cabY,-0.2f)*Mat4::scale(0.06f,cabH*0.9f,0.12f), body); // B-pillars
        drawBox(vp, base*Mat4::translation(0.82f,cabY,-0.2f)*Mat4::scale(0.06f,cabH*0.9f,0.12f), body);
        drawBox(vp, base*Mat4::translation(0,cabY,0.82f)*Mat4::rotationX(0.5f)*Mat4::scale(1.5f,cabH*0.95f,0.05f), glassC); // windshield slope
        drawBox(vp, base*Mat4::translation(0,cabY,-1.22f)*Mat4::rotationX(-0.45f)*Mat4::scale(1.5f,cabH*0.9f,0.05f), glassC); // rear glass slope
    }
    drawBox(vp, base*Mat4::translation(0,0.45f,len/2+0.02f)*Mat4::scale(1.5f,0.3f,0.08f), dark); // grille
    drawBox(vp, base*Mat4::translation(0,0.28f,len/2+0.06f)*Mat4::scale(1.85f,0.22f,0.12f), chrome); // front bumper
    drawBox(vp, base*Mat4::translation(0,0.28f,-len/2-0.06f)*Mat4::scale(1.85f,0.22f,0.12f), chrome); // rear bumper
    drawBox(vp, base*Mat4::translation(0,0.5f,-len/2-0.1f)*Mat4::scale(0.5f,0.16f,0.03f), plate); // plate
    drawBox(vp, base*Mat4::translation(-0.95f,1.05f,0.75f)*Mat4::scale(0.08f,0.14f,0.22f), dark); // mirrors
    drawBox(vp, base*Mat4::translation(0.95f,1.05f,0.75f)*Mat4::scale(0.08f,0.14f,0.22f), dark);
    drawBox(vp, base*Mat4::translation(-0.91f,0.72f,0.1f)*Mat4::scale(0.02f,0.05f,0.3f), chrome); // door handles
    drawBox(vp, base*Mat4::translation(0.91f,0.72f,0.1f)*Mat4::scale(0.02f,0.05f,0.3f), chrome);
    drawBoxTex(vp, base*Mat4::translation(0,0.82f,len/2-0.55f)*Mat4::rotationX(0.16f)*Mat4::scale(1.7f,0.1f,1.1f), body, TEX_METAL, 1.0f); // sloped hood (0.6)
    drawBoxTex(vp, base*Mat4::translation(0,0.88f,-len/2+0.5f)*Mat4::rotationX(-0.12f)*Mat4::scale(1.7f,0.08f,0.9f), body, TEX_METAL, 1.0f); // trunk slope (0.8)
    drawBox(vp, base*Mat4::translation(-0.92f,0.78f,0)*Mat4::scale(0.02f,0.045f,len*0.8f), chrome); // chrome character lines
    drawBox(vp, base*Mat4::translation(0.92f,0.78f,0)*Mat4::scale(0.02f,0.045f,len*0.8f), chrome);
    drawBox(vp, base*Mat4::translation(0,0.5f,len/2+0.07f)*Mat4::scale(1.4f,0.04f,0.02f), chrome); // grille bars
    drawBox(vp, base*Mat4::translation(0,0.4f,len/2+0.07f)*Mat4::scale(1.4f,0.04f,0.02f), chrome);
    float wx[4]={-0.85f,0.85f,-0.85f,0.85f}, wz[4]={1.35f,1.35f,-1.35f,-1.35f};
    for(int i=0;i<4;i++){
        // 0.9.3: arch is now a thin inset trim above the wheel (old 0.34-wide dark
        // box stuck out past the body side and read as a black slab under the car)
        drawBox(vp, base*Mat4::translation(wx[i]*1.02f,0.68f,wz[i])*Mat4::scale(0.1f,0.14f,0.95f), dark); // wheel arch trim
        drawCyl(vp, base*Mat4::translation(wx[i],0.32f,wz[i])*Mat4::rotationZ(1.5708f)*Mat4::rotationY(c.wheelRot)*Mat4::scale(0.64f,0.3f,0.64f), dark, TEX_METAL);
        drawCyl(vp, base*Mat4::translation(wx[i]+(wx[i]<0?-0.14f:0.14f),0.32f,wz[i])*Mat4::rotationZ(1.5708f)*Mat4::scale(0.32f,0.06f,0.32f), chrome, TEX_METAL); // hubcap
    }
    // 0.9.3 details (proportions after Kenney Car Kit / Quaternius Cars CC0
    // references, procedural boxes only): indicators, front plate, mirror stalks,
    // door seams, and the driver door panel that swings during enter/exit anim.
    { float ind[4]={1.1f,0.55f,0.1f,1};
      drawBox(vp, base*Mat4::translation(-0.78f,0.62f,len/2+0.04f)*Mat4::scale(0.16f,0.12f,0.05f), ind);
      drawBox(vp, base*Mat4::translation(0.78f,0.62f,len/2+0.04f)*Mat4::scale(0.16f,0.12f,0.05f), ind);
      drawBox(vp, base*Mat4::translation(-0.78f,0.62f,-len/2-0.04f)*Mat4::scale(0.16f,0.12f,0.05f), ind);
      drawBox(vp, base*Mat4::translation(0.78f,0.62f,-len/2-0.04f)*Mat4::scale(0.16f,0.12f,0.05f), ind); }
    drawBox(vp, base*Mat4::translation(0,0.3f,len/2+0.13f)*Mat4::scale(0.5f,0.15f,0.03f), plate); // front plate
    drawBox(vp, base*Mat4::translation(-0.88f,1.02f,0.72f)*Mat4::scale(0.14f,0.04f,0.05f), dark); // mirror stalks
    drawBox(vp, base*Mat4::translation(0.88f,1.02f,0.72f)*Mat4::scale(0.14f,0.04f,0.05f), dark);
    drawBox(vp, base*Mat4::translation(-0.91f,0.62f,0.55f)*Mat4::scale(0.015f,0.55f,0.03f), dark); // door seams
    drawBox(vp, base*Mat4::translation(0.91f,0.62f,0.55f)*Mat4::scale(0.015f,0.55f,0.03f), dark);
    drawBox(vp, base*Mat4::translation(-0.91f,0.62f,-0.5f)*Mat4::scale(0.015f,0.55f,0.03f), dark);
    drawBox(vp, base*Mat4::translation(0.91f,0.62f,-0.5f)*Mat4::scale(0.015f,0.55f,0.03f), dark);
    if(c.doorOpen>0.01f){ // driver door (local -X side = player side), hinged at front edge
        Mat4 hinge = base * Mat4::translation(-0.92f,0.78f,0.55f) * Mat4::rotationY(c.doorOpen*1.15f);
        drawBoxTex(vp, hinge*Mat4::translation(0,0,-0.52f)*Mat4::scale(0.06f,0.66f,1.05f), body, TEX_METAL, 1.0f);
        drawBox(vp, hinge*Mat4::translation(0,0.42f,-0.52f)*Mat4::scale(0.05f,0.3f,0.9f), glassC); // door glass
        drawBox(vp, hinge*Mat4::translation(-0.05f,0.05f,-0.85f)*Mat4::scale(0.03f,0.05f,0.22f), chrome); // handle
    }
    // 0.7 vehicle details: exhaust, antenna, side skirts, window frames, type extras
    drawCyl(vp, base*Mat4::translation(-0.6f,0.18f,-len/2-0.15f)*Mat4::rotationX(1.5708f)*Mat4::scale(0.1f,0.3f,0.1f), chrome, TEX_METAL); // exhaust
    drawBox(vp, base*Mat4::translation(0.7f,1.55f,-0.95f)*Mat4::scale(0.03f,0.35f,0.03f), dark); // antenna
    drawBox(vp, base*Mat4::translation(-0.92f,0.3f,0)*Mat4::scale(0.05f,0.18f,len*0.7f), dark); // side skirts
    drawBox(vp, base*Mat4::translation(0.92f,0.3f,0)*Mat4::scale(0.05f,0.18f,len*0.7f), dark);
    if(c.type!="pickup"){
        drawBox(vp, base*Mat4::translation(-0.82f,roofY-0.04f,-0.2f)*Mat4::scale(0.04f,0.05f,2.0f), chrome); // window frame top
        drawBox(vp, base*Mat4::translation(0.82f,roofY-0.04f,-0.2f)*Mat4::scale(0.04f,0.05f,2.0f), chrome);
    }
    if(c.type=="suv"){
        drawBox(vp, base*Mat4::translation(-0.6f,roofY+0.1f,-0.2f)*Mat4::scale(0.08f,0.07f,1.7f), dark); // roof rails
        drawBox(vp, base*Mat4::translation(0.6f,roofY+0.1f,-0.2f)*Mat4::scale(0.08f,0.07f,1.7f), dark);
        drawBox(vp, base*Mat4::translation(0,0.75f,-len/2-0.12f)*Mat4::scale(0.9f,0.7f,0.12f), dark); // spare wheel cover
    }
    if(c.police) drawBox(vp, base*Mat4::translation(0,0.5f,len/2+0.22f)*Mat4::scale(1.6f,0.5f,0.1f), dark); // push bar
    if(c.headlights){ float hl[4]={1.7f,1.6f,1.05f,1};
        drawBox(vp, base*Mat4::translation(-0.6f,0.65f,len/2+0.03f)*Mat4::scale(0.35f,0.18f,0.06f), hl);
        drawBox(vp, base*Mat4::translation(0.6f,0.65f,len/2+0.03f)*Mat4::scale(0.35f,0.18f,0.06f), hl);
        float tl[4]={1.4f,0.25f,0.2f,1};
        drawBox(vp, base*Mat4::translation(-0.6f,0.65f,-len/2-0.03f)*Mat4::scale(0.35f,0.15f,0.06f), tl);
        drawBox(vp, base*Mat4::translation(0.6f,0.65f,-len/2-0.03f)*Mat4::scale(0.35f,0.15f,0.06f), tl);
        if (c.speed < -0.3f) { float rv[4]={1.5f,1.5f,1.45f,1}; // 0.9.3 reverse lights
            drawBox(vp, base*Mat4::translation(-0.35f,0.65f,-len/2-0.03f)*Mat4::scale(0.14f,0.12f,0.06f), rv);
            drawBox(vp, base*Mat4::translation(0.35f,0.65f,-len/2-0.03f)*Mat4::scale(0.14f,0.12f,0.06f), rv); }
        // 0.8 night light cones, 0.9.3 rework: soft ELLIPSE pools (flattened
        // cylinders) with lower emissive. The old hard-edged red rectangle behind
        // the car read as a mysterious red slab on the grass in the 0.9.2
        // screenshot; the taillight pool is now smaller and much dimmer, and
        // both pools sit at y=0.12 so they are not buried under promenade slabs.
        float pool[4]={0.42f,0.37f,0.25f,1}; float warm[4]={1.0f,0.85f,0.55f,1};
        drawCylE(vp, base*Mat4::translation(0,0.12f,len/2+2.9f)*Mat4::scale(2.7f,0.02f,5.4f), pool, TEX_NONE, 0.13f, warm);
        // 0.9.4 headlight volumetric cones (Tyndall, balanced/HD): two tilted
        // additive-ish cylinders from the lamps toward the road ahead.
        if (effectiveTier()>=1) {
            float cone[4]={0.5f,0.46f,0.32f,1};
            for (int s2=-1;s2<=1;s2+=2)
                drawCylE(vp, base*Mat4::translation(s2*0.6f,0.45f,len/2+3.4f)*Mat4::rotationX(1.35f)*Mat4::scale(1.5f,6.5f,1.5f), cone, TEX_NONE, 0.07f, warm);
        }
        float rpool[4]={0.3f,0.08f,0.06f,1}; float red[4]={1.0f,0.2f,0.15f,1};
        drawCylE(vp, base*Mat4::translation(0,0.12f,-len/2-0.8f)*Mat4::scale(1.7f,0.02f,1.3f), rpool, TEX_NONE, 0.07f, red); }
    // 0.9.3 damage stages (visual only; collision box unchanged):
    //  <75 dented front panel, <50 cracked windshield + popped hood + one light out,
    //  <45 smoke, <15 fire flicker. Impact speed already scales hp loss in Engine.
    if(c.hp<75){ float dent[4]={body[0]*0.55f,body[1]*0.55f,body[2]*0.55f,1};
        drawBox(vp, base*Mat4::translation(0.45f,0.55f,len/2+0.02f)*Mat4::rotationY(0.18f)*Mat4::scale(0.7f,0.3f,0.1f), dent);
        drawBox(vp, base*Mat4::translation(-0.5f,0.5f,-len/2-0.02f)*Mat4::rotationY(-0.15f)*Mat4::scale(0.6f,0.28f,0.1f), dent); }
    if(c.hp<50){ float crack[4]={0.85f,0.9f,0.95f,1};
        for(int i=0;i<3;i++) drawBox(vp, base*Mat4::translation(-0.3f+i*0.3f,1.15f,0.86f)*Mat4::rotationZ(0.5f-i*0.4f)*Mat4::scale(0.03f,0.5f,0.02f), crack);
        drawBox(vp, base*Mat4::translation(0,0.95f,len/2-0.5f)*Mat4::rotationX(-0.22f)*Mat4::scale(1.5f,0.06f,0.9f), body); // popped hood
        float dead[4]={0.15f,0.15f,0.15f,1};
        drawBox(vp, base*Mat4::translation(-0.6f,0.65f,len/2+0.05f)*Mat4::scale(0.35f,0.18f,0.06f), dead); } // one headlight out
    if(c.hp<45){ float sm[4]={0.35f,0.35f,0.38f,1};
        for(int i=0;i<3;i++) drawBox(vp, base*Mat4::translation(0.1f*i-0.1f,1.1f+i*0.45f,len/2-0.4f)*Mat4::scale(0.4f+i*0.15f,0.35f,0.4f+i*0.15f), sm); }
    if(c.hp<15){ float fl=(std::sin(gTime*17.0f+c.pos.x)*0.5f+0.5f);
        float fire[4]={1.4f,0.55f+0.3f*fl,0.12f,1};
        drawBox(vp, base*Mat4::translation(0,1.0f+0.15f*fl,len/2-0.4f)*Mat4::scale(0.55f,0.5f+0.3f*fl,0.55f), fire); }
    if(c.type=="taxi"){ float y[4]={1.2f,1.05f,0.3f,1}; drawBox(vp, base*Mat4::translation(0,roofY+0.14f,-0.2f)*Mat4::scale(0.8f,0.22f,0.4f), y); }
    if(c.police){ bool ph=((int)(gTime*3))%2==0;
        float rd[4]={1.4f,0.2f,0.15f,1}; float bl[4]={0.25f,0.45f,1.4f,1}; float dim[4]={0.4f,0.15f,0.15f,1}; float dimb[4]={0.12f,0.2f,0.5f,1};
        drawBox(vp, base*Mat4::translation(-0.3f,roofY+0.14f,-0.2f)*Mat4::scale(0.55f,0.18f,0.5f), ph?rd:dim);
        drawBox(vp, base*Mat4::translation(0.3f,roofY+0.14f,-0.2f)*Mat4::scale(0.55f,0.18f,0.5f), ph?dimb:bl); }
}
void Renderer::drawPed(const Mat4& vp, const Ped& p, float time){
    // 0.9.9 BLOCKY character (Minecraft-style, original): cubic head with a
    // simple drawn face, box torso/arms/legs, walk arm/leg swing. Used for
    // NPC targets and LAN remote players. Height ~1.8m, feet at p.pos.y.
    if(!p.alive && !p.down) return;
    float bob = p.down?0:std::abs(std::sin(p.walkPhase))*0.04f;
    float y = p.pos.y + (p.down?0.25f:0.0f);
    Mat4 base = Mat4::translation(p.pos.x, y, p.pos.z) * Mat4::rotationY(p.yaw);
    if(p.down) base = base * Mat4::rotationX(-1.35f); // fallen
    float body[4]={p.color[0],p.color[1],p.color[2],1};
    float skin[4]={0.88f,0.69f,0.52f,1};
    float pants[4]={0.18f,0.2f,0.38f,1};
    float shoe[4]={0.12f,0.12f,0.14f,1};
    float hair[4]={0.25f,0.16f,0.08f,1};
    float sw = p.down?0:std::sin(p.walkPhase)*0.5f; // swing angle (rad)
    // legs (boxes pivoting at hip y=0.8)
    drawBox(vp, base*Mat4::translation(-0.13f,0.8f+bob,0)*Mat4::rotationX(sw)*Mat4::translation(0,-0.4f,0)*Mat4::scale(0.22f,0.8f,0.24f), pants);
    drawBox(vp, base*Mat4::translation( 0.13f,0.8f+bob,0)*Mat4::rotationX(-sw)*Mat4::translation(0,-0.4f,0)*Mat4::scale(0.22f,0.8f,0.24f), pants);
    // torso
    drawBox(vp, base*Mat4::translation(0,1.12f+bob,0)*Mat4::scale(0.55f,0.65f,0.3f), body);
    // arms (boxes pivoting at shoulder y=1.38), opposite swing
    drawBox(vp, base*Mat4::translation(-0.36f,1.38f+bob,0)*Mat4::rotationX(-sw)*Mat4::translation(0,-0.32f,0)*Mat4::scale(0.16f,0.65f,0.18f), body);
    drawBox(vp, base*Mat4::translation( 0.36f,1.38f+bob,0)*Mat4::rotationX(sw)*Mat4::translation(0,-0.32f,0)*Mat4::scale(0.16f,0.65f,0.18f), body);
    // cubic head + hair cap + simple face (eyes/mouth) on +Z face
    drawBox(vp, base*Mat4::translation(0,1.7f+bob,0)*Mat4::scale(0.5f,0.5f,0.5f), skin);
    drawBox(vp, base*Mat4::translation(0,1.93f+bob,-0.02f)*Mat4::scale(0.52f,0.08f,0.52f), hair);
    float dark[4]={0.1f,0.08f,0.08f,1};
    drawBox(vp, base*Mat4::translation(-0.11f,1.74f+bob,0.26f)*Mat4::scale(0.07f,0.09f,0.02f), dark);
    drawBox(vp, base*Mat4::translation( 0.11f,1.74f+bob,0.26f)*Mat4::scale(0.07f,0.09f,0.02f), dark);
    drawBox(vp, base*Mat4::translation(0,1.58f+bob,0.26f)*Mat4::scale(0.14f,0.04f,0.02f), dark);
    if(p.hostile){ float g[4]={0.1f,0.1f,0.1f,1}; drawBox(vp, base*Mat4::translation(0.3f,1.15f+bob,0.35f)*Mat4::scale(0.07f,0.12f,0.55f), g); }
    (void)time; (void)shoe;
}
// 0.9.9 blocky mobs (original): pig/cow/sheep animals + zombie/skeleton-like
// hostiles, all boxes. kind: 0 pig 1 cow 2 sheep 3 zombie 4 skeleton.
void Renderer::drawMob(const Mat4& vp, const Mob& m, float time){
    if(!m.alive) return;
    Mat4 base = Mat4::translation(m.pos.x, m.pos.y, m.pos.z) * Mat4::rotationY(m.yaw);
    float sw = std::sin(m.walkPhase)*0.4f;
    float hurt = m.hurtT>0?0.5f:0.0f;
    auto tint=[&](float r,float g,float b,float out[4]){ out[0]=std::min(1.0f,r+hurt); out[1]=g*(1-hurt*0.5f); out[2]=b*(1-hurt*0.5f); out[3]=1; };
    float c1[4],c2[4],dark[4]={0.1f,0.08f,0.08f,1};
    if(m.kind<3){ // quadruped animal: body, head, 4 legs, tail/ears by kind
        if(m.kind==0) tint(0.92f,0.62f,0.62f,c1);       // pig pink
        else if(m.kind==1) tint(0.45f,0.32f,0.22f,c1);  // cow brown
        else tint(0.9f,0.9f,0.88f,c1);                  // sheep wool white
        tint(0.3f,0.22f,0.16f,c2);
        drawBox(vp, base*Mat4::translation(0,0.62f,0)*Mat4::scale(0.55f,0.5f,0.95f), c1);       // body
        drawBox(vp, base*Mat4::translation(0,0.78f,0.62f)*Mat4::scale(0.42f,0.4f,0.35f), c1);   // head
        drawBox(vp, base*Mat4::translation(-0.1f,0.82f,0.81f)*Mat4::scale(0.06f,0.08f,0.02f), dark); // eyes
        drawBox(vp, base*Mat4::translation( 0.1f,0.82f,0.81f)*Mat4::scale(0.06f,0.08f,0.02f), dark);
        if(m.kind==0) drawBox(vp, base*Mat4::translation(0,0.72f,0.82f)*Mat4::scale(0.16f,0.12f,0.04f), c2); // snout
        if(m.kind==1){ drawBox(vp, base*Mat4::translation(-0.26f,0.95f,0.6f)*Mat4::scale(0.08f,0.06f,0.2f), c2); // horns
                       drawBox(vp, base*Mat4::translation( 0.26f,0.95f,0.6f)*Mat4::scale(0.08f,0.06f,0.2f), c2); }
        const float lx[4]={-0.18f,0.18f,-0.18f,0.18f}, lz[4]={0.32f,0.32f,-0.32f,-0.32f};
        for(int i=0;i<4;i++){ float a=(i%2==0)?sw:-sw;
            drawBox(vp, base*Mat4::translation(lx[i],0.38f,lz[i])*Mat4::rotationX(a)*Mat4::translation(0,-0.19f,0)*Mat4::scale(0.13f,0.38f,0.13f), c2); }
    } else { // hostile humanoid (zombie green / skeleton pale), arms forward
        if(m.kind==3) tint(0.3f,0.55f,0.28f,c1); else tint(0.82f,0.82f,0.78f,c1);
        tint(0.2f,0.25f,0.35f,c2);
        drawBox(vp, base*Mat4::translation(-0.13f,0.8f,0)*Mat4::rotationX(sw)*Mat4::translation(0,-0.4f,0)*Mat4::scale(0.22f,0.8f,0.24f), c2);
        drawBox(vp, base*Mat4::translation( 0.13f,0.8f,0)*Mat4::rotationX(-sw)*Mat4::translation(0,-0.4f,0)*Mat4::scale(0.22f,0.8f,0.24f), c2);
        drawBox(vp, base*Mat4::translation(0,1.12f,0)*Mat4::scale(0.55f,0.65f,0.3f), c1);
        drawBox(vp, base*Mat4::translation(-0.36f,1.35f,0.15f)*Mat4::rotationX(-1.2f)*Mat4::translation(0,-0.3f,0)*Mat4::scale(0.15f,0.6f,0.16f), c1); // arms reaching forward
        drawBox(vp, base*Mat4::translation( 0.36f,1.35f,0.15f)*Mat4::rotationX(-1.2f)*Mat4::translation(0,-0.3f,0)*Mat4::scale(0.15f,0.6f,0.16f), c1);
        drawBox(vp, base*Mat4::translation(0,1.7f,0)*Mat4::scale(0.5f,0.5f,0.5f), c1);
        drawBox(vp, base*Mat4::translation(-0.11f,1.74f,0.26f)*Mat4::scale(0.08f,0.08f,0.02f), dark);
        drawBox(vp, base*Mat4::translation( 0.11f,1.74f,0.26f)*Mat4::scale(0.08f,0.08f,0.02f), dark);
    }
    (void)time;
}
void Renderer::buildBatches(const World& world){
    // 0.9.1 static batching: bake every static box into merged meshes grouped by
    // texture id (own implementation; concept: group-by-material batching as in
    // Unity's static batching / SRP Batcher documentation). Per-box tint, UV scale
    // and emissive (constant + night-scaled) are baked into vertex attributes; the
    // night factor itself stays a per-frame uniform (uNight). Any GL error sets
    // batchFailed_ and render() falls back to the per-box loop.
    batchBuilt_=true;
    if(!batchProg_){ batchFailed_=true; return; }
    std::vector<float> data[TEX_COUNT];
    static const float warm[3]={1.0f,0.78f,0.42f};
    for(const auto& b: world.boxes){
        int tex = (b.tex>TEX_NONE && b.tex<TEX_COUNT) ? b.tex : TEX_NONE;
        Mat4 model = Mat4::translation(b.center)*Mat4::rotationY(b.rotY)*Mat4::rotationX(b.rotX)*Mat4::scale(b.size.x,b.size.y,b.size.z);
        const float* emCol = (b.emissive>0.0f) ? b.color : warm;
        auto& out = data[tex];
        // 0.9.7 rounded edges with a constant world-space radius (capped), so
        // buildings/props lose the hard square look. Sharp cube kept for sign
        // panels (text), thin ground/road slabs (would open gaps) and very
        // large masses. Collision stays the original AABB (World unchanged).
        std::vector<float> verts;
        { float minDim=std::min(b.size.x,std::min(b.size.y,b.size.z));
          float maxDim=std::max(b.size.x,std::max(b.size.y,b.size.z));
          bool groundSlab = b.size.y<0.35f && (b.size.x>18.0f||b.size.z>18.0f);
          bool round = tex<TEX_SIGN0 && !groundSlab && minDim>0.09f && maxDim<90.0f;
          // 0.9.9 (user: "方块太圆了"): near-cubic — radius 0.14->0.05 of min
          // dim, cap 0.16->0.06m. Only a small edge bevel remains; voxel
          // blocks are plain cubes (Voxel::buildMesh). Rocks/trees stay round.
          if(round){ float r=clampf(minDim*0.05f,0.01f,0.06f); genRoundedBox(verts, r/b.size.x, r/b.size.y, r/b.size.z, 2); }
          else verts.assign(cubeData, cubeData+36*8); }
        for(size_t i=0;i<verts.size()/8;i++){
            const float* cv = &verts[i*8];
            float x=cv[0],y=cv[1],z=cv[2];
            float wx = model.m[0]*x + model.m[4]*y + model.m[8]*z + model.m[12];
            float wy = model.m[1]*x + model.m[5]*y + model.m[9]*z + model.m[13];
            float wz = model.m[2]*x + model.m[6]*y + model.m[10]*z + model.m[14];
            float nx=cv[3],ny=cv[4],nz=cv[5];
            float wnx = model.m[0]*nx + model.m[4]*ny + model.m[8]*nz;
            float wny = model.m[1]*nx + model.m[5]*ny + model.m[9]*nz;
            float wnz = model.m[2]*nx + model.m[6]*ny + model.m[10]*nz;
            out.push_back(wx); out.push_back(wy); out.push_back(wz);
            out.push_back(wnx); out.push_back(wny); out.push_back(wnz);
            out.push_back(cv[6]*b.uvScale); out.push_back(cv[7]*b.uvScale);
            out.push_back(b.color[0]); out.push_back(b.color[1]); out.push_back(b.color[2]); out.push_back(b.color[3]);
            out.push_back(b.emissive); out.push_back(b.emissiveNight);
            out.push_back(emCol[0]); out.push_back(emCol[1]); out.push_back(emCol[2]);
            out.push_back(b.mat); // 0.9.4 material id
        }
    }
    batches_.clear();
    for(int t=0;t<TEX_COUNT;t++){
        if(data[t].empty()) continue;
        BatchGroup g; g.tex=t; g.count=(int)(data[t].size()/18);
        glGenVertexArrays(1,&g.vao); glBindVertexArray(g.vao);
        glGenBuffers(1,&g.vbo); glBindBuffer(GL_ARRAY_BUFFER,g.vbo);
        glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(data[t].size()*sizeof(float)), data[t].data(), GL_STATIC_DRAW);
        const GLsizei stride = 18*sizeof(float);
        glEnableVertexAttribArray(0); glVertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,stride,(void*)0);
        glEnableVertexAttribArray(1); glVertexAttribPointer(1,3,GL_FLOAT,GL_FALSE,stride,(void*)(3*sizeof(float)));
        glEnableVertexAttribArray(2); glVertexAttribPointer(2,2,GL_FLOAT,GL_FALSE,stride,(void*)(6*sizeof(float)));
        glEnableVertexAttribArray(3); glVertexAttribPointer(3,4,GL_FLOAT,GL_FALSE,stride,(void*)(8*sizeof(float)));
        glEnableVertexAttribArray(4); glVertexAttribPointer(4,2,GL_FLOAT,GL_FALSE,stride,(void*)(12*sizeof(float)));
        glEnableVertexAttribArray(5); glVertexAttribPointer(5,3,GL_FLOAT,GL_FALSE,stride,(void*)(14*sizeof(float)));
        glEnableVertexAttribArray(6); glVertexAttribPointer(6,1,GL_FLOAT,GL_FALSE,stride,(void*)(17*sizeof(float)));
        batches_.push_back(g);
    }
    GLenum err=glGetError();
    if(err!=GL_NO_ERROR || batches_.empty()){ batchFailed_=true; LOGE("batch build failed err=0x%x, per-box fallback", err); batches_.clear(); return; }
    LOGE("static batches built: %zu groups, %zu boxes", batches_.size(), world.boxes.size());
}
void Renderer::drawBatches(const Mat4& vp, const Vec3& eye){
    glUseProgram(batchProg_);
    glUniformMatrix4fv(bVP_,1,GL_FALSE,vp.m);
    glUniform3f(bLight_,gSunDir[0],gSunDir[1],gSunDir[2]);
    glUniform3f(bCam_,eye.x,eye.y,eye.z);
    glUniform3f(bFog_,gFog[0],gFog[1],gFog[2]); glUniform1f(bFogDist_,gFogDist);
    glUniform3f(bSun_,gSun[0],gSun[1],gSun[2]);
    glUniform1f(bNight_,gNight);
    glUniform1f(bTime_,gTime); glUniform1f(bRain_,rainF_); glUniform1f(bNightF_,gNight);
    // 0.9.4 dynamic lamps: nearest 6 streetlights to the camera (night only)
    // 0.9.5 anti-flicker: slots persist across frames and fade in/out
    // (weight -> 1 for lamps in the nearest set, -> 0 otherwise), so the
    // light pool no longer pops when the nearest-6 set changes or reorders.
    {
        float lp[18]={0}; float lw[6]={0,0,0,0,0,0}; int n=0;
        if (worldPtr_ && gNight>0.05f) {
            const auto& lamps = worldPtr_->lamps;
            // target set: indices of nearest 6 lamps
            int tgt[6]; float tgtD[6]; for(int i=0;i<6;i++){ tgt[i]=-1; tgtD[i]=1e18f; }
            for (int li=0; li<(int)lamps.size(); li++) {
                const auto& L = lamps[li];
                float dx=L.x-eye.x, dy=L.y-eye.y, dz=L.z-eye.z; float d2=dx*dx+dy*dy+dz*dz;
                int worst=0; for(int i=1;i<4;i++) if(tgtD[i]>tgtD[worst]) worst=i; // 0.9.7: nearest 4 dynamic lamps (was 6)
                if (d2<tgtD[worst]) { tgtD[worst]=d2; tgt[worst]=li; }
            }
            auto inTgt=[&](int idx){ for(int i=0;i<6;i++) if(tgt[i]==idx) return true; return false; };
            auto inSlot=[&](int idx){ for(int i=0;i<6;i++) if(lampSlotIdx_[i]==idx) return true; return false; };
            // fade existing slots toward their target state; free dead slots
            for(int i=0;i<6;i++){
                if(lampSlotIdx_[i]>=0 && !inTgt(lampSlotIdx_[i])){
                    lampSlotW_[i]-=0.08f;
                    if(lampSlotW_[i]<=0.0f){ lampSlotW_[i]=0.0f; lampSlotIdx_[i]=-1; }
                } else if(lampSlotIdx_[i]>=0){
                    lampSlotW_[i]=std::min(1.0f,lampSlotW_[i]+0.08f);
                }
            }
            // fill free slots with unmatched targets
            for(int t=0;t<6;t++){
                if(tgt[t]<0 || inSlot(tgt[t])) continue;
                for(int i=0;i<6;i++) if(lampSlotIdx_[i]<0){ lampSlotIdx_[i]=tgt[t]; lampSlotW_[i]=0.08f; break; }
            }
            for(int i=0;i<6;i++){
                if(lampSlotIdx_[i]>=0 && lampSlotIdx_[i]<(int)lamps.size()){
                    const auto& L=lamps[lampSlotIdx_[i]];
                    lp[i*3]=L.x; lp[i*3+1]=L.y; lp[i*3+2]=L.z; lw[i]=lampSlotW_[i]; n++;
                }
            }
        } else {
            for(int i=0;i<6;i++){ lampSlotIdx_[i]=-1; lampSlotW_[i]=0.0f; }
        }
        glUniform3fv(bLampPos_,6,lp); glUniform1fv(bLampW_,6,lw); glUniform1i(bLampN_,n);
    }
    glUniform1i(bTex_,0);
    glActiveTexture(GL_TEXTURE0);
    for(const auto& g: batches_){
        bool useTex = g.tex>TEX_NONE && g.tex<TEX_COUNT && tex_[g.tex]!=0;
        glUniform1f(bUseTex_,useTex?1.0f:0.0f);
        glBindTexture(GL_TEXTURE_2D,useTex?tex_[g.tex]:0);
        glBindVertexArray(g.vao);
        glDrawArrays(GL_TRIANGLES,0,g.count);
    }
}
// 0.9.6 CGTE: upload a CPU mesh in batch vertex format (18 floats/vert).
Renderer::BatchGroup Renderer::uploadBatchMesh(const std::vector<float>& data){
    BatchGroup g; g.tex=0; g.count=(int)(data.size()/18);
    glGenVertexArrays(1,&g.vao); glBindVertexArray(g.vao);
    glGenBuffers(1,&g.vbo); glBindBuffer(GL_ARRAY_BUFFER,g.vbo);
    glBufferData(GL_ARRAY_BUFFER,(GLsizeiptr)(data.size()*sizeof(float)),data.data(),GL_STATIC_DRAW);
    const GLsizei stride=18*sizeof(float);
    glEnableVertexAttribArray(0); glVertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,stride,(void*)0);
    glEnableVertexAttribArray(1); glVertexAttribPointer(1,3,GL_FLOAT,GL_FALSE,stride,(void*)(3*sizeof(float)));
    glEnableVertexAttribArray(2); glVertexAttribPointer(2,2,GL_FLOAT,GL_FALSE,stride,(void*)(6*sizeof(float)));
    glEnableVertexAttribArray(3); glVertexAttribPointer(3,4,GL_FLOAT,GL_FALSE,stride,(void*)(8*sizeof(float)));
    glEnableVertexAttribArray(4); glVertexAttribPointer(4,2,GL_FLOAT,GL_FALSE,stride,(void*)(12*sizeof(float)));
    glEnableVertexAttribArray(5); glVertexAttribPointer(5,3,GL_FLOAT,GL_FALSE,stride,(void*)(14*sizeof(float)));
    glEnableVertexAttribArray(6); glVertexAttribPointer(6,1,GL_FLOAT,GL_FALSE,stride,(void*)(17*sizeof(float)));
    return g;
}
void Renderer::drawBatchGroup(const BatchGroup& g, const Mat4& vp, const Vec3& eye){
    if(!batchProg_ || !g.vao || g.count<=0) return;
    glUseProgram(batchProg_);
    glUniformMatrix4fv(bVP_,1,GL_FALSE,vp.m);
    glUniform3f(bLight_,gSunDir[0],gSunDir[1],gSunDir[2]);
    glUniform3f(bCam_,eye.x,eye.y,eye.z);
    glUniform3f(bFog_,gFog[0],gFog[1],gFog[2]); glUniform1f(bFogDist_,gFogDist);
    glUniform3f(bSun_,gSun[0],gSun[1],gSun[2]);
    glUniform1f(bNight_,gNight);
    glUniform1f(bTime_,gTime); glUniform1f(bRain_,rainF_); glUniform1f(bNightF_,gNight);
    float lp[18]={0}; float lw[6]={0,0,0,0,0,0};
    glUniform3fv(bLampPos_,6,lp); glUniform1fv(bLampW_,6,lw); glUniform1i(bLampN_,0);
    glUniform1i(bTex_,0); glUniform1f(bUseTex_,0.0f);
    glBindVertexArray(g.vao);
    glDrawArrays(GL_TRIANGLES,0,g.count);
}

// ---------------- 0.9.9 glTF rendering ----------------
// Models arrive CPU-side from GltfLoader (tinygltf + stb_image). Here they are
// baked into the existing batch vertex format (18 floats/vert) so they share
// the GLES3 batch shader, azure-sky lighting, fog and lamp lighting.
// World instances are baked in world space; gun viewmodels stay in model
// space and are drawn with VP * gunBase * orient.
static void pushBatchVert(std::vector<float>& out, Vec3 p, Vec3 n, float u, float v,
                          const float* tint, float emissive, const float* emCol, float mat){
    out.push_back(p.x); out.push_back(p.y); out.push_back(p.z);
    out.push_back(n.x); out.push_back(n.y); out.push_back(n.z);
    out.push_back(u); out.push_back(v);
    out.push_back(tint[0]); out.push_back(tint[1]); out.push_back(tint[2]); out.push_back(tint[3]);
    out.push_back(emissive); out.push_back(0.0f);
    out.push_back(emCol[0]); out.push_back(emCol[1]); out.push_back(emCol[2]);
    out.push_back(mat);
}
static Vec3 xformP(const Mat4& m, Vec3 v){
    return {m.m[0]*v.x+m.m[4]*v.y+m.m[8]*v.z+m.m[12], m.m[1]*v.x+m.m[5]*v.y+m.m[9]*v.z+m.m[13], m.m[2]*v.x+m.m[6]*v.y+m.m[10]*v.z+m.m[14]};
}
static Vec3 xformN(const Mat4& m, Vec3 v){
    Vec3 r{m.m[0]*v.x+m.m[4]*v.y+m.m[8]*v.z, m.m[1]*v.x+m.m[5]*v.y+m.m[9]*v.z, m.m[2]*v.x+m.m[6]*v.y+m.m[10]*v.z};
    return r.normalized();
}
GLuint Renderer::gltfTexture(const GltfModel& m, int imageIdx, const std::string& modelName){
    if(imageIdx<0||imageIdx>=(int)m.images.size()) return 0;
    std::string key=modelName+"#"+std::to_string(imageIdx);
    auto it=gltfTexCache_.find(key);
    if(it!=gltfTexCache_.end()) return it->second;
    const GltfImage& im=m.images[imageIdx];
    GLuint tex=0;
    if(im.decoded && im.w>0 && im.h>0 && (int)im.rgba.size()>=im.w*im.h*4){
        glGenTextures(1,&tex); glBindTexture(GL_TEXTURE_2D,tex);
        glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,im.w,im.h,0,GL_RGBA,GL_UNSIGNED_BYTE,im.rgba.data());
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_REPEAT);
        glGenerateMipmap(GL_TEXTURE_2D);
        // 0.9.9: anisotropic filtering when available (source resolution kept)
        static float maxAniso=-1;
        if(maxAniso<0){ maxAniso=1.0f; const char* exts=(const char*)glGetString(GL_EXTENSIONS);
            if(exts && std::strstr(exts,"GL_EXT_texture_filter_anisotropic")){ GLfloat v=1; glGetFloatv(0x84FF,&v); if(v>1) maxAniso=std::min(v,8.0f); } }
        if(maxAniso>1.0f) glTexParameterf(GL_TEXTURE_2D,0x84FE,maxAniso);
    }
    gltfTexCache_[key]=tex;
    return tex;
}
static void bakePrim(std::vector<float>& out, const GltfModel& m, const GltfPrim& prim, const Mat4& w){
    GltfMaterial def;
    const GltfMaterial& mat = (prim.material>=0 && prim.material<(int)m.mats.size()) ? m.mats[prim.material] : def;
    float em = std::max(mat.emissive[0],std::max(mat.emissive[1],mat.emissive[2]));
    float matId = mat.metallic>0.6f ? 1.0f : 0.0f; // metallic -> glassy spec path in batch shader
    size_t vc = prim.pos.size()/3;
    for(size_t t=0;t+2<prim.idx.size();t+=3){
        for(int k=0;k<3;k++){
            uint32_t vi=prim.idx[t+k]; if(vi>=vc) continue;
            Vec3 p = xformP(w,{prim.pos[vi*3],prim.pos[vi*3+1],prim.pos[vi*3+2]});
            Vec3 n = prim.norm.size()==prim.pos.size() ? xformN(w,{prim.norm[vi*3],prim.norm[vi*3+1],prim.norm[vi*3+2]}) : Vec3{0,1,0};
            float u = prim.uv.size()==vc*2 ? prim.uv[vi*2] : 0.0f;
            float v = prim.uv.size()==vc*2 ? prim.uv[vi*2+1] : 0.0f;
            float tint[4]={mat.baseColor[0],mat.baseColor[1],mat.baseColor[2],mat.baseColor[3]};
            if(prim.col.size()==vc*4){ tint[0]*=prim.col[vi*4]; tint[1]*=prim.col[vi*4+1]; tint[2]*=prim.col[vi*4+2]; tint[3]*=prim.col[vi*4+3]; }
            pushBatchVert(out,p,n,u,v,tint,em,mat.emissive,matId);
        }
    }
}
void Renderer::buildGltfGpu(const GltfScene& scene){
    for(auto& g:gltfWorld_){ if(g.g.vbo) glDeleteBuffers(1,&g.g.vbo); if(g.g.vao) glDeleteVertexArrays(1,&g.g.vao); }
    gltfWorld_.clear();
    for(auto& kv:gltfView_) for(auto& g:kv.second){ if(g.g.vbo) glDeleteBuffers(1,&g.g.vbo); if(g.g.vao) glDeleteVertexArrays(1,&g.g.vao); }
    gltfView_.clear();
    // world instances, grouped per (instance, prim) — counts are small
    for(const auto& inst: scene.instances){
        auto mit=scene.models.find(inst.model);
        if(mit==scene.models.end()||!mit->second.ok) continue;
        const GltfModel& m=mit->second;
        Mat4 w = Mat4::translation(inst.pos)*Mat4::rotationY(inst.yaw)*Mat4::scale(inst.scale,inst.scale,inst.scale);
        for(const auto& prim: m.prims){
            std::vector<float> data; bakePrim(data,m,prim,w);
            if(data.empty()) continue;
            GltfGpuGroup gg; gg.g=uploadBatchMesh(data);
            const GltfMaterial& mat=(prim.material>=0&&prim.material<(int)m.mats.size())?m.mats[prim.material]:GltfMaterial{};
            gg.tex=gltfTexture(m,mat.baseTex,inst.model);
            gg.doubleSided=mat.doubleSided;
            gltfWorld_.push_back(gg);
        }
    }
    // viewmodel meshes for every loaded model (model space, centred by caller)
    for(const auto& kv: scene.models){
        const GltfModel& m=kv.second;
        if(!m.ok) continue;
        std::vector<GltfGpuGroup> groups;
        for(const auto& prim: m.prims){
            std::vector<float> data; bakePrim(data,m,prim,Mat4::identity());
            if(data.empty()) continue;
            GltfGpuGroup gg; gg.g=uploadBatchMesh(data);
            const GltfMaterial& mat=(prim.material>=0&&prim.material<(int)m.mats.size())?m.mats[prim.material]:GltfMaterial{};
            gg.tex=gltfTexture(m,mat.baseTex,kv.first);
            gg.doubleSided=mat.doubleSided;
            groups.push_back(gg);
        }
        if(!groups.empty()) gltfView_[kv.first]=std::move(groups);
    }
    gltfVerSeen_=scene.version;
}
void Renderer::drawGltfGroup(const Mat4& vp, const Vec3& eye, const GltfGpuGroup& gg){
    glUseProgram(batchProg_);
    glUniformMatrix4fv(bVP_,1,GL_FALSE,vp.m);
    glUniform3f(bLight_,gSunDir[0],gSunDir[1],gSunDir[2]);
    glUniform3f(bCam_,eye.x,eye.y,eye.z);
    glUniform3f(bFog_,gFog[0],gFog[1],gFog[2]); glUniform1f(bFogDist_,gFogDist);
    glUniform3f(bSun_,gSun[0],gSun[1],gSun[2]);
    glUniform1f(bNight_,gNight); glUniform1f(bNightF_,gNight);
    glUniform1f(bTime_,gTime); glUniform1f(bRain_,rainF_);
    float lp[18]={0}; float lw[6]={0,0,0,0,0,0};
    glUniform3fv(bLampPos_,6,lp); glUniform1fv(bLampW_,6,lw); glUniform1i(bLampN_,0);
    glUniform1i(bTex_,0);
    glActiveTexture(GL_TEXTURE0);
    glUniform1f(bUseTex_, gg.tex?1.0f:0.0f);
    glBindTexture(GL_TEXTURE_2D, gg.tex);
    if(gg.doubleSided) glDisable(GL_CULL_FACE); else glEnable(GL_CULL_FACE);
    glBindVertexArray(gg.g.vao);
    glDrawArrays(GL_TRIANGLES,0,gg.g.count);
    glEnable(GL_CULL_FACE);
}
void Renderer::drawGltfWorld(const Mat4& vp, const Vec3& eye, const RenderState& st){
    if(!st.gltf || !st.gltfEnabled || !batchProg_) return;
    if(gltfVerSeen_!=st.gltf->version) buildGltfGpu(*st.gltf);
    for(const auto& gg: gltfWorld_) drawGltfGroup(vp,eye,gg);
}
bool Renderer::drawGltfViewmodel(const Mat4& vp, const Mat4& gunBase, const RenderState& st){
    if(!st.gltf || !st.gltfEnabled || !batchProg_) return false;
    if(gltfVerSeen_!=st.gltf->version) buildGltfGpu(*st.gltf);
    // weaponIdx: 0 akm 1 m4a1 2 mp5 3 s12k 4 mosin 5 pistol 6 knife
    static const char* kGunModel[7]={"gun_ak","gun_ak","gun_mp5",nullptr,"gun_sniper","gun_pistol",nullptr};
    int wi=st.weaponIdx;
    if(wi<0||wi>6||!kGunModel[wi]) return false;
    auto it=gltfView_.find(kGunModel[wi]);
    auto mit=st.gltf->models.find(kGunModel[wi]);
    if(it==gltfView_.end()||mit==st.gltf->models.end()) return false;
    const GltfModel& m=mit->second;
    Vec3 sz{m.aabb.max.x-m.aabb.min.x, m.aabb.max.y-m.aabb.min.y, m.aabb.max.z-m.aabb.min.z};
    Vec3 ctr{(m.aabb.min.x+m.aabb.max.x)*0.5f,(m.aabb.min.y+m.aabb.max.y)*0.5f,(m.aabb.min.z+m.aabb.max.z)*0.5f};
    float len=std::max(sz.x,sz.z);
    if(len<1e-4f) return false;
    float targetLen = (wi==5)?0.34f:0.9f;
    float sc=targetLen/len;
    // Align longest horizontal axis to +Z (viewmodel forward); centre the model.
    Mat4 orient = (sz.x>sz.z) ? Mat4::rotationY(-1.5708f) : Mat4::identity();
    Mat4 vm = gunBase * Mat4::translation(0,0,0.12f) * orient * Mat4::scale(sc,sc,sc) * Mat4::translation(-ctr.x,-ctr.y,-ctr.z);
    Mat4 full = vp * vm;
    // eye for lighting: use gun position approx (camera eye is fine for spec)
    Vec3 eye = xformP(gunBase, {0,0,0});
    for(const auto& gg: it->second) drawGltfGroup(full,eye,gg);
    return true;
}
void Renderer::drawChunkDebug(const Mat4& vp, const RenderState& st){
    // Tier colours: PERMANENT gold, ACTIVE green, SEMI yellow, UNLOADED grey.
    const ChunkManager* mgr = st.demoMode==1 && st.terrain ? &st.terrain->chunks
                            : (worldPtr_ ? &worldPtr_->chunks : nullptr);
    if(!mgr) return;
    int pcx=chunkCoord(st.playerPos.x), pcz=chunkCoord(st.playerPos.z);
    int R=mgr->cfg.semiR+1;
    for(int cz=pcz-R;cz<=pcz+R;cz++) for(int cx=pcx-R;cx<=pcx+R;cx++){
        ChunkTier t=mgr->tierAt(cx,cz,pcx,pcz);
        float col[4]={0.5f,0.5f,0.5f,1};
        if(t==ChunkTier::PERMANENT){ col[0]=1.0f;col[1]=0.8f;col[2]=0.15f; }
        else if(t==ChunkTier::ACTIVE){ col[0]=0.2f;col[1]=1.0f;col[2]=0.3f; }
        else if(t==ChunkTier::SEMI){ col[0]=1.0f;col[1]=1.0f;col[2]=0.2f; }
        float x0=cx*CHUNK_SIZE, z0=cz*CHUNK_SIZE;
        float gy=0.3f;
        if(st.demoMode==1&&st.terrain) gy=st.terrain->heightAt(x0+32,z0+32)+0.4f;
        else if(st.demoMode==2&&st.voxel) gy=st.voxel->groundHeightAt(x0+32,z0+32)+0.15f;
        drawBoxE(vp,Mat4::translation(x0+32,gy,z0+0.15f)*Mat4::scale(64,0.15f,0.3f),col,TEX_NONE,1,0.8f,col);
        drawBoxE(vp,Mat4::translation(x0+32,gy,z0+63.85f)*Mat4::scale(64,0.15f,0.3f),col,TEX_NONE,1,0.8f,col);
        drawBoxE(vp,Mat4::translation(x0+0.15f,gy,z0+32)*Mat4::scale(0.3f,0.15f,64),col,TEX_NONE,1,0.8f,col);
        drawBoxE(vp,Mat4::translation(x0+63.85f,gy,z0+32)*Mat4::scale(0.3f,0.15f,64),col,TEX_NONE,1,0.8f,col);
    }
}
// 0.9.9 FIX (device bug "无法放置和挖掘方块"): this block used to live inside
// drawDemo(), which render() only calls when demoMode!=0 — so in the arena
// (demoMode==0) placed blocks were edited/collided but NEVER drawn. It is
// now its own function called from the arena branch of render().
void Renderer::drawArenaVoxel(const Mat4& vp, const Vec3& eye, const RenderState& st){
// 0.9.8 arena placed blocks (demoMode 0): own mesh buffer, rebuilt on edit
if(st.demoMode==0 && st.arenaVoxel){
    const VoxelWorld& av=*st.arenaVoxel;
    if(!arenaVoxelBufBuilt_ || arenaVoxelVerSeen_!=av.version()){
        if(arenaVoxelBuf_.vbo) glDeleteBuffers(1,&arenaVoxelBuf_.vbo);
        if(arenaVoxelBuf_.vao) glDeleteVertexArrays(1,&arenaVoxelBuf_.vao);
        std::vector<float> mesh; av.buildMesh(mesh);
        arenaVoxelBuf_=uploadBatchMesh(mesh); arenaVoxelBufBuilt_=true; arenaVoxelVerSeen_=av.version();
    }
    drawBatchGroup(arenaVoxelBuf_,vp,eye);
    // highlight targeted block
    Vec3 e2{st.playerPos.x,st.playerPos.y+st.eyeH,st.playerPos.z};
    float cp=std::cos(st.fpPitch), sp=std::sin(st.fpPitch);
    Vec3 dir{std::sin(st.camYaw)*cp,sp,std::cos(st.camYaw)*cp};
    VoxelHit h=av.raycast(e2,dir,6.0f);
    if(h.hit){
        float hl[4]={1,1,1,1}; float bx=av.originX()+h.bx, by=h.by, bz=av.originZ()+h.bz;
        for(int i=0;i<2;i++) for(int j=0;j<2;j++){
            drawBoxE(vp,Mat4::translation(bx+0.5f,by+i,bz+j)*Mat4::scale(1.04f,0.05f,0.05f),hl,TEX_NONE,1,1.2f,hl);
            drawBoxE(vp,Mat4::translation(bx+j,by+i,bz+0.5f)*Mat4::scale(0.05f,0.05f,1.04f),hl,TEX_NONE,1,1.2f,hl);
            drawBoxE(vp,Mat4::translation(bx+i,by+0.5f,bz+j)*Mat4::scale(0.05f,1.04f,0.05f),hl,TEX_NONE,1,1.2f,hl);
        }
    }
}
}
void Renderer::drawDemo(const Mat4& vp, const Vec3& eye, const RenderState& st){
    if(st.demoMode==1 && st.terrain){
        const Terrain& ter=*st.terrain;
        int pcx=chunkCoord(st.playerPos.x), pcz=chunkCoord(st.playerPos.z);
        int budget=2; // max chunk mesh builds per frame (anti-hitch, documented)
        // drop buffers outside the semi ring (permanent chunks keep theirs)
        for(auto it=terrainBufs_.begin();it!=terrainBufs_.end();){
            int cx=(int)(it->first>>32)-32768, cz=(int)(it->first&0xffffffff)-32768;
            if(ter.chunks.tierAt(cx,cz,pcx,pcz)==ChunkTier::UNLOADED){
                if(it->second.vbo) glDeleteBuffers(1,&it->second.vbo);
                if(it->second.vao) glDeleteVertexArrays(1,&it->second.vao);
                terrainLod_.erase(it->first); it=terrainBufs_.erase(it);
            } else ++it;
        }
        for(int cz=pcz-ter.chunks.cfg.semiR;cz<=pcz+ter.chunks.cfg.semiR;cz++)
        for(int cx=pcx-ter.chunks.cfg.semiR;cx<=pcx+ter.chunks.cfg.semiR;cx++){
            ChunkTier t=ter.chunks.tierAt(cx,cz,pcx,pcz);
            if(t==ChunkTier::UNLOADED) continue;
            int lod=(t==ChunkTier::SEMI)?8:2;
            int64_t k=chunkKey(cx,cz);
            auto it=terrainBufs_.find(k);
            bool need=(it==terrainBufs_.end())||terrainLod_[k]!=lod;
            if(need&&budget>0){
                budget--;
                if(it!=terrainBufs_.end()){ if(it->second.vbo) glDeleteBuffers(1,&it->second.vbo); if(it->second.vao) glDeleteVertexArrays(1,&it->second.vao); }
                std::vector<float> mesh; ter.buildChunkMesh(cx,cz,lod,mesh);
                terrainBufs_[k]=uploadBatchMesh(mesh); terrainLod_[k]=lod;
            }
            auto jt=terrainBufs_.find(k);
            if(jt!=terrainBufs_.end()) drawBatchGroup(jt->second,vp,eye);
        }
        // water plane + scatter (trees/rocks/bushes) on ACTIVE chunks near player
        { float wc[4]={0.1f,0.35f,0.6f,1};
          drawBox(vp,Mat4::translation(Terrain::OX,Terrain::WATER_Y-0.06f,Terrain::OZ)*Mat4::scale(950,0.12f,950),wc); }
        float trunk[4]={0.4f,0.28f,0.16f,1}, leaf[4]={0.22f,0.5f,0.2f,1}, rock[4]={0.5f,0.5f,0.52f,1};
        std::vector<ScatterItem> sc;
        for(int cz=pcz-2;cz<=pcz+2;cz++) for(int cx=pcx-2;cx<=pcx+2;cx++){
            sc.clear(); ter.scatterForChunk(cx,cz,sc);
            for(auto& s:sc){
                float dx=s.pos.x-eye.x, dz=s.pos.z-eye.z; if(dx*dx+dz*dz>170*170) continue;
                if(s.kind==0){ drawCyl(vp,Mat4::translation(s.pos.x,s.pos.y+1.1f*s.scale,s.pos.z)*Mat4::scale(0.35f*s.scale,2.2f*s.scale,0.35f*s.scale),trunk,TEX_WOOD);
                               drawSphere(vp,Mat4::translation(s.pos.x,s.pos.y+3.0f*s.scale,s.pos.z)*Mat4::scale(2.6f*s.scale,2.2f*s.scale,2.6f*s.scale),leaf,TEX_NONE); }
                else if(s.kind==1){ drawSphere(vp,Mat4::translation(s.pos.x,s.pos.y+0.3f*s.scale,s.pos.z)*Mat4::scale(1.4f*s.scale,0.9f*s.scale,1.2f*s.scale),rock,TEX_NONE); }
                else { drawSphere(vp,Mat4::translation(s.pos.x,s.pos.y+0.4f*s.scale,s.pos.z)*Mat4::scale(1.1f*s.scale,0.8f*s.scale,1.1f*s.scale),leaf,TEX_NONE); }
            }
        }
    } else if(st.demoMode==2 && st.voxel){
        const VoxelWorld& vox=*st.voxel;
        if(!voxelBufBuilt_ || voxelVerSeen_!=vox.version()){
            if(voxelBuf_.vbo) glDeleteBuffers(1,&voxelBuf_.vbo);
            if(voxelBuf_.vao) glDeleteVertexArrays(1,&voxelBuf_.vao);
            std::vector<float> mesh; vox.buildMesh(mesh);
            voxelBuf_=uploadBatchMesh(mesh); voxelBufBuilt_=true; voxelVerSeen_=vox.version();
        }
        drawBatchGroup(voxelBuf_,vp,eye);
        // highlight targeted block (12 thin emissive edges)
        Vec3 e2{st.playerPos.x,st.playerPos.y+st.eyeH,st.playerPos.z};
        float cp=std::cos(st.fpPitch), sp=std::sin(st.fpPitch);
        Vec3 dir{std::sin(st.camYaw)*cp,sp,std::cos(st.camYaw)*cp};
        VoxelHit h=vox.raycast(e2,dir,6.0f);
        if(h.hit){
            float hl[4]={1,1,1,1}; float bx=VoxelWorld::OX+h.bx, by=h.by, bz=VoxelWorld::OZ+h.bz;
            for(int i=0;i<2;i++) for(int j=0;j<2;j++){
                drawBoxE(vp,Mat4::translation(bx+0.5f,by+i,bz+j)*Mat4::scale(1.04f,0.05f,0.05f),hl,TEX_NONE,1,1.2f,hl);
                drawBoxE(vp,Mat4::translation(bx+j,by+i,bz+0.5f)*Mat4::scale(0.05f,0.05f,1.04f),hl,TEX_NONE,1,1.2f,hl);
                drawBoxE(vp,Mat4::translation(bx+i,by+0.5f,bz+j)*Mat4::scale(0.05f,1.04f,0.05f),hl,TEX_NONE,1,1.2f,hl);
            }
        }
    }
    drawArenaVoxel(vp, eye, st); // 0.9.9: also reachable from arena branch
    if(!st.firstPerson){ // simple TP body so the demo reads in third person
        float body[4]={0.2f,0.35f,0.8f,1}, skin[4]={0.85f,0.62f,0.45f,1};
        Mat4 base=Mat4::translation(st.playerPos)*Mat4::rotationY(st.playerYaw);
        drawBox(vp,base*Mat4::translation(0,0.95f*st.playerScale,0)*Mat4::scale(0.55f*st.playerScale,1.1f*st.playerScale,0.3f*st.playerScale),body); // 0.9.8 admin size
        drawBox(vp,base*Mat4::translation(0,1.72f,0)*Mat4::scale(0.34f,0.36f,0.34f),skin);
    }
    if(st.chunkDebug) drawChunkDebug(vp,st);
}
void Renderer::render(const RenderState& st, const World& world, const Skeleton& skel){
    if(!ready_) return;
    applyPendingQuality(); // 0.9.1: GL-thread application of setQuality() requests
    frameCount_++;
    if(frameCount_==1) LOGE("first frame");
    if(frameCount_>30) upgradeOneTexture(); // progressive 512 upgrade, 1/frame
    gTime=st.time; rainF_=st.rain?1.0f:0.0f; worldPtr_=&world;
    if(width_<=0||height_<=0) return;
    if(!sceneFbo_) { if(!makeFbos()) return; }
    // --- scene to FBO (MSAA renderbuffer if enabled, resolved later) ---
    bool useMsaa = msaaSamples_>0 && msaaFbo_!=0;
    glBindFramebuffer(GL_FRAMEBUFFER,useMsaa?msaaFbo_:sceneFbo_); glViewport(0,0,width_,height_);
    glEnable(GL_DEPTH_TEST); glDisable(GL_BLEND);
    { // day/night sky + sun
        float t=st.dayTime;
        float dayF = clampf(std::sin((t-6.0f)/12.0f*3.14159f),0.0f,1.0f); // 0 night .. 1 noon
        float duskF = clampf(1.0f-std::abs(t-18.5f)/1.5f,0.0f,1.0f)+clampf(1.0f-std::abs(t-6.0f)/1.2f,0.0f,1.0f);
        // 0.9.7 azure sky (user: 不要紫色，要真正天空的蔚蓝色）: pale blue horizon
        // by day, dark blue at night, only a whisper of warm at dawn/dusk.
        float skyR=0.03f+0.55f*dayF+0.18f*duskF, skyG=0.05f+0.68f*dayF+0.06f*duskF, skyB=0.12f+0.78f*dayF+0.02f*duskF;
        gNight = clampf(1.0f-dayF*1.5f,0.0f,1.0f); // emissive window factor
        if(st.rain){ skyR*=0.65f; skyG*=0.7f; skyB*=0.8f; }
        glClearColor(skyR,skyG,skyB,1);
        gFog[0]=skyR; gFog[1]=skyG; gFog[2]=skyB;
        float sunA=(t-6.0f)/12.0f*3.14159f;
        gSunDir[0]=std::cos(sunA)*0.6f; gSunDir[1]=std::max(0.08f,std::sin(sunA)); gSunDir[2]=0.35f;
        float sunI=0.42f+0.75f*dayF; // 0.9.3: night floor raised (moonlight) so streets/buildings read at night
        if(st.rain) sunI*=0.7f;
        // 0.9.5 realistic light colour: dawn pink -> noon white -> dusk
        // orange -> night blue moonlight. Hemisphere ambient already follows
        // sky colour via uFog/uSun in the shaders.
        float dawnF = clampf(1.0f-std::abs(t-6.4f)/1.1f,0.0f,1.0f);
        float duskO = clampf(1.0f-std::abs(t-18.3f)/1.3f,0.0f,1.0f);
        float cr=1.0f, cg=0.92f+0.08f*dayF, cb=0.8f+0.2f*dayF;
        cr+=0.05f*dawnF; cg-=0.32f*dawnF; cb-=0.18f*dawnF;          // dawn pink
        cg-=0.3f*duskO; cb-=0.42f*duskO;                            // dusk orange
        float moonF = 1.0f-dayF;                                    // night blue
        cr=cr*(1.0f-moonF*0.45f); cg=cg*(1.0f-moonF*0.25f); cb=cb*(1.0f+moonF*0.25f);
        // 0.9.5 lightning: brief sky/sun flash during rain (deterministic)
        float flash=0.0f;
        if(st.rain){
            float seed=std::floor(st.time/6.0f);
            float hs=std::sin(seed*12.9898f)*43758.5453f; float hh=hs-std::floor(hs);
            float lt=std::fmod(st.time,6.0f);
            if(hh>0.5f && (lt<0.1f || (lt>0.24f&&lt<0.32f))) flash=0.5f+0.6f*hh;
        }
        gSun[0]=sunI*cr+flash; gSun[1]=sunI*cg+flash; gSun[2]=sunI*cb+flash*1.05f;
        gFogDist = st.rain ? 420.0f : 900.0f; // 0.9.5 rain fog closes in
    }
    glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
    // 0.9.4: sky is drawn AFTER the camera is known (see below, world-fixed sky).
    float aspect=height_>0?float(width_)/height_:1;
    float fov = st.ads?0.55f:1.05f;
    Mat4 proj=Mat4::perspective(fov,aspect,0.1f,3500.0f); // 0.9: 1:1 HK map far plane (near stays 0.1)
    Vec3 eye, target;
    const Vehicle* car = world.drivingIdx>=0 ? &world.vehicles[world.drivingIdx] : nullptr;
    if (st.firstPerson && !st.driving) {
        // FIRST PERSON (ported from extraction_game): forward=(sin yaw, cos yaw) in NOVA convention.
        // NOTE: extraction_game Java used forward=(-sin,-cos); do NOT copy its formula here.
        float cp=std::cos(st.fpPitch), sp=std::sin(st.fpPitch);
        // 0.9.4: stance eye height + landing dip + ragdoll fall drop the eye;
        // lean shifts the eye sideways (Engine wall-clamps the offset).
        float eyeH = st.eyeH - st.landDip - (st.dying ? 0.85f : 0.0f);
        float rx=-std::cos(st.camYaw), rz=std::sin(st.camYaw); // right=(-cos,sin)
        eye = {st.playerPos.x + rx*st.lean, st.playerPos.y+eyeH, st.playerPos.z + rz*st.lean};
        Vec3 fwd{std::sin(st.camYaw)*cp, sp, std::cos(st.camYaw)*cp};
        target = eye + fwd;
    } else if (st.driving && car) {
        target = {car->pos.x,1.0f,car->pos.z};
        float cyaw = car->yaw + st.camYaw;
        float dist=9.0f;
        eye={target.x - std::sin(cyaw)*std::cos(st.camPitch)*dist,
             target.y + std::sin(st.camPitch)*dist,
             target.z - std::cos(cyaw)*std::cos(st.camPitch)*dist};
    } else {
        target = {st.playerPos.x,st.playerPos.y+1.4f,st.playerPos.z};
        float dist=6.0f;
        eye={target.x - std::sin(st.camYaw)*std::cos(st.camPitch)*dist,
             target.y + std::sin(st.camPitch)*dist,
             target.z - std::cos(st.camYaw)*std::cos(st.camPitch)*dist};
    }
    // 0.9.3 enter/exit car animation: blend the eye between first-person and the
    // chase camera while the player slides to/from the seat (Engine lerps the
    // player position; this only smooths the camera transition).
    if (st.carAnim >= 0 && st.carAnimIdx >= 0 && st.carAnimIdx < (int)world.vehicles.size()) {
        const Vehicle& ac = world.vehicles[st.carAnimIdx];
        float cp2=std::cos(st.fpPitch), sp2=std::sin(st.fpPitch);
        Vec3 fpEye{st.playerPos.x, st.playerPos.y+1.62f, st.playerPos.z};
        Vec3 fpTgt = fpEye + Vec3{std::sin(st.camYaw)*cp2, sp2, std::cos(st.camYaw)*cp2};
        Vec3 chTgt{ac.pos.x,1.0f,ac.pos.z};
        float cyaw2 = ac.yaw + st.camYaw;
        Vec3 chEye{chTgt.x - std::sin(cyaw2)*std::cos(st.camPitch)*9.0f,
                   chTgt.y + std::sin(st.camPitch)*9.0f,
                   chTgt.z - std::cos(cyaw2)*std::cos(st.camPitch)*9.0f};
        float t = clampf(st.carAnim,0.0f,1.0f); t = t*t*(3.0f-2.0f*t); // smoothstep
        float k = st.carAnimEnter ? t : 1.0f-t;
        eye = fpEye + (chEye-fpEye)*k;
        target = fpTgt + (chTgt-fpTgt)*k;
    }
    // 0.7 camera collision: never let the eye sit inside solid geometry (0.6 screenshot
    // showed a wall filling the whole screen). FP: pull back along -forward; TP/driving:
    // pull toward target. Walls are thin (0.3m) so a short pull-back always escapes.
    // 0.8.1 strengthened （穿模 report): (a) TP/driving now RAYCASTS the target->eye
    // segment every 0.15m and stops the eye at the last free sample (min 0.4m from
    // target), so a wall behind the player shortens the boom instead of the eye
    // ending up inside/behind it; (b) FP uses a larger solid margin (0.18m, above the
    // 0.1 near plane) so the near plane itself never slices into a wall the player
    // faces point-blank. Near plane stays 0.1.
    {
        auto pointInSolid=[&](Vec3 p,float margin)->bool{
            for(const auto& b: world.boxes){ if(!b.collider) continue;
                if(std::abs(p.x-b.center.x)<b.size.x/2+margin && std::abs(p.y-b.center.y)<b.size.y/2+margin && std::abs(p.z-b.center.z)<b.size.z/2+margin) return true; }
            for(const auto& d: world.doors){ AABB db=d.box();
                if(p.x>db.min.x-margin&&p.x<db.max.x+margin&&p.y>db.min.y&&p.y<db.max.y&&p.z>db.min.z-margin&&p.z<db.max.z+margin) return true; }
            return false;
        };
        if (st.firstPerson && !st.driving) {
            const float M=0.18f;
            if (pointInSolid(eye,M)) {
                Vec3 back = (eye-target).normalized();
                if (back.length()<0.01f) back={0,0,-1};
                for (int i=0;i<24 && pointInSolid(eye,M);i++) eye = eye + back*0.12f; // step away from wall
                target = eye + (target-eye).normalized()*1.0f;
            }
        } else {
            // TP / driving: boom raycast from target out to desired eye
            Vec3 dir = eye - target;
            float dist = dir.length();
            if (dist > 0.01f) {
                dir = dir * (1.0f/dist);
                float free = dist;
                for (float d=0.4f; d<=dist; d+=0.15f) {
                    if (pointInSolid(target + dir*d, 0.12f)) { free = std::max(0.4f, d-0.15f); break; }
                }
                eye = target + dir*free;
            }
            if (pointInSolid(eye,0.12f)) { // fallback: dolly in until free
                for (int i=0;i<24 && pointInSolid(eye,0.12f);i++) eye = eye + (target-eye).normalized()*0.25f;
            }
        }
    }
    // 0.9.4 lean roll: tilt the up vector sideways by the lean amount (FP only)
    Vec3 upV{0,1,0};
    if (st.firstPerson && !st.driving && st.lean!=0) {
        float rx=-std::cos(st.camYaw), rz=std::sin(st.camYaw);
        float roll=st.lean*0.35f; // ~8 degrees at full lean
        upV={rx*std::sin(roll), std::cos(roll), rz*std::sin(roll)};
    }
    Mat4 vp = proj * lookAt(eye,target,upV);
    { // 0.9.4 world-fixed sky: gradient + sun disc at the WORLD sun direction +
      // clouds on a world plane (parallax from camera position, slow drift).
      // Drawn first with depth off; the scene overdraws it. (Old screen-uv sky
      // made clouds follow the camera 1:1 — user device report.)
        glDisable(GL_DEPTH_TEST); glDepthMask(GL_FALSE);
        glUseProgram(skyProg_);
        float t2=st.dayTime; float dayF2=clampf(std::sin((t2-6.0f)/12.0f*3.14159f),0.0f,1.0f);
        float dusk2=clampf(1.0f-std::abs(t2-18.5f)/1.5f,0.0f,1.0f);
        Vec3 fwd=(target-eye).normalized();
        Vec3 right=cross(fwd,{0,1,0}).normalized();
        Vec3 up2=cross(right,fwd);
        glUniform3f(glGetUniformLocation(skyProg_,"uTop"), 0.02f+0.10f*dayF2, 0.04f+0.28f*dayF2, 0.10f+0.62f*dayF2); // 0.9.7 deep azure zenith
        glUniform3f(glGetUniformLocation(skyProg_,"uBot"), gFog[0],gFog[1],gFog[2]);
        glUniform3f(glGetUniformLocation(skyProg_,"uSunDir"), gSunDir[0],gSunDir[1],gSunDir[2]);
        glUniform3f(glGetUniformLocation(skyProg_,"uFwd"), fwd.x,fwd.y,fwd.z);
        glUniform3f(glGetUniformLocation(skyProg_,"uRight"), right.x,right.y,right.z);
        glUniform3f(glGetUniformLocation(skyProg_,"uUp"), up2.x,up2.y,up2.z);
        glUniform3f(glGetUniformLocation(skyProg_,"uCamPos"), eye.x,eye.y,eye.z);
        glUniform1f(glGetUniformLocation(skyProg_,"uTanFov"), std::tan(fov*0.5f));
        glUniform1f(glGetUniformLocation(skyProg_,"uAspect"), aspect);
        glUniform1f(glGetUniformLocation(skyProg_,"uTime"), st.time);
        glUniform1f(glGetUniformLocation(skyProg_,"uDay"), std::max(dayF2,dusk2*0.7f));
        glBindVertexArray(quadVao_); glDrawArrays(GL_TRIANGLES,0,6);
        glDepthMask(GL_TRUE); glEnable(GL_DEPTH_TEST);
    }
    glUseProgram(sceneProg_); glUniform3f(uCam_,eye.x,eye.y,eye.z);
    if(st.demoMode!=0){ drawDemo(vp,eye,st); } else { // 0.9.6 CGTE demos replace the HK world draw
    if(!batchBuilt_ && !batchFailed_) buildBatches(world); // 0.9.1: one-time static batch bake
    if(!batchFailed_ && !batches_.empty()){
        drawBatches(vp, eye); // whole static world in <=TEX_COUNT draw calls (fog handles distance)
    drawArenaVoxel(vp, eye, st); // 0.9.9: placed blocks visible in arena (was dead code in drawDemo)
    drawGltfWorld(vp, eye, st); // 0.9.9 glTF props
    } else for (const auto& b : world.boxes) {
        // 0.9 distance culling for 1:1 HK map: skip small boxes >700m away (ground/water/hills are large, always drawn)
        { float dx=b.center.x-eye.x, dy=b.center.y-eye.y, dz=b.center.z-eye.z;
          float d2=dx*dx+dy*dy+dz*dz;
          float big=std::max(b.size.x,std::max(b.size.y,b.size.z));
          if(d2>700.0f*700.0f && big<80.0f) continue; }
        // 0.8 emissive: neon signs glow always (tint color); windows glow warm at night
        float em = b.emissive + b.emissiveNight*gNight;
        static const float warm[4]={1.0f,0.78f,0.42f,1};
        const float* emCol = (b.emissive>0.0f) ? b.color : warm;
        drawBoxE(vp, Mat4::translation(b.center)*Mat4::rotationY(b.rotY)*Mat4::rotationX(b.rotX)*Mat4::scale(b.size.x,b.size.y,b.size.z), b.color, b.tex, b.uvScale, em, emCol);
    }
    // 0.6 blob shadows (balanced/hd only; smooth = none) + night lamp light pools.
    // 0.9.3: shadows/pools are flat ELLIPSES (cylinders) sized per vehicle type at
    // y=0.11 — the old fixed 2.2x4.8 boxes were hard dark slabs (and the same size
    // for a bus as for a moto), and at y=0.03 they sank under promenade slabs.
    if (st.qualityTier>0) {
        float sh[4]={0.02f,0.02f,0.03f,1};
        for (const auto& v : world.vehicles) {
            Vec3 h = v.halfExtents();
            drawCyl(vp, Mat4::translation(v.pos.x,0.11f,v.pos.z)*Mat4::rotationY(v.yaw)*Mat4::scale(h.x*2.15f,0.02f,h.z*2.15f), sh, TEX_NONE);
        }
        if(st.npcsEnabled) for (const auto& pd : world.peds) if(pd.alive||pd.down)
            drawCyl(vp, Mat4::translation(pd.pos.x,0.11f,pd.pos.z)*Mat4::scale(0.9f,0.02f,0.9f), sh, TEX_NONE);
        if(!st.driving) drawCyl(vp, Mat4::translation(st.playerPos.x,0.11f,st.playerPos.z)*Mat4::scale(0.9f,0.02f,0.9f), sh, TEX_NONE);
    }
    { bool night2 = st.dayTime<6.5f||st.dayTime>18.5f;
      if(night2){ float pool[4]={0.5f,0.44f,0.28f,1}; float warm[4]={1.0f,0.85f,0.55f,1};
        // 0.9.4 wet-road feel: rain makes lamp pools bigger/brighter (puddle reflections)
        float ps = st.rain?4.6f:3.4f; float pe = st.rain?0.22f:0.12f; // 0.9.7 smaller/dimmer pools (fewer lights)
        for (const auto& lp : world.lamps) drawCylE(vp, Mat4::translation(lp.x,0.14f,lp.z)*Mat4::scale(ps,0.02f,ps), pool, TEX_NONE, pe, warm); } }
    // traffic lights (cycle by time) + night lamp glow
    for (const auto& tl : world.trafficLights) {
        float pole[4]={0.2f,0.2f,0.22f,1};
        drawBox(vp, Mat4::translation(tl.x,1.6f,tl.z)*Mat4::scale(0.16f,3.2f,0.16f), pole);
        int phase = (int)(st.time/6.0f)%3;
        float cols[3][4]={{1.2f,0.2f,0.15f,1},{1.2f,0.9f,0.2f,1},{0.25f,1.2f,0.35f,1}};
        float off[4]={0.25f,0.25f,0.28f,1};
        for(int i=0;i<3;i++) drawBox(vp, Mat4::translation(tl.x,3.1f-i*0.42f,tl.z)*Mat4::scale(0.34f,0.34f,0.2f), phase==i?cols[i]:off);
    }
    { // 0.9.5: lamp heads are round now (sphere). The old glow BOX (0.55)
      // sat 0.025m from the World lamp-head box (0.5) on every face ->
      // z-fighting flicker at distance ("灯光点闪烁"). A sphere has no
      // coplanar faces with the head box, so it cannot z-fight.
      float poleC[4]={0.3f,0.3f,0.32f,1};
      bool night = st.dayTime<6.5f||st.dayTime>18.5f;
      float glow[4]={1.5f,1.35f,0.85f,1}; float warm[4]={1.0f,0.85f,0.55f,1};
      float dayHead[4]={0.85f,0.85f,0.8f,1};
      for (const auto& lp : world.lamps) {
        float dx=lp.x-eye.x, dz=lp.z-eye.z;
        if (dx*dx+dz*dz > 200.0f*200.0f) continue;
        drawCyl(vp, Mat4::translation(lp.x,2.2f,lp.z)*Mat4::scale(0.22f,4.4f,0.22f), poleC, TEX_METAL); // round pole
        if(night) drawSphereE(vp, Mat4::translation(lp)*Mat4::scale(0.62f,0.62f,0.62f), glow, TEX_NONE, 1.2f, warm);
        else drawSphere(vp, Mat4::translation(lp)*Mat4::scale(0.58f,0.58f,0.58f), dayHead, TEX_NONE);
      } }
    // 0.9.3 Tyndall effect (fake volumetrics, quality>=balanced, distance-culled):
    // night streetlight cones (3 stacked shrinking cylinders) + dawn/dusk sun shafts.
    if (st.qualityTier>=1) {
        bool night = st.dayTime<6.5f||st.dayTime>18.5f;
        if (night) {
            float cone[4]={0.45f,0.4f,0.26f,1}; float warm[4]={1.0f,0.85f,0.55f,1};
            for (const auto& lp : world.lamps) {
                float dx=lp.x-eye.x, dz=lp.z-eye.z;
                if (dx*dx+dz*dz > 160.0f*160.0f) continue;
                drawCylE(vp, Mat4::translation(lp.x,3.6f,lp.z)*Mat4::scale(0.9f,1.8f,0.9f), cone, TEX_NONE, 0.06f, warm); // 0.9.7 subtler Tyndall
                drawCylE(vp, Mat4::translation(lp.x,1.9f,lp.z)*Mat4::scale(2.2f,1.8f,2.2f), cone, TEX_NONE, 0.04f, warm);
                drawCylE(vp, Mat4::translation(lp.x,0.7f,lp.z)*Mat4::scale(3.6f,0.9f,3.6f), cone, TEX_NONE, 0.03f, warm); // 0.9.5: bottom at 0.25, clear of the light pool (was intersecting it)
            }
        }
        float duskF = clampf(1.0f-std::abs(st.dayTime-18.5f)/1.5f,0.0f,1.0f)+clampf(1.0f-std::abs(st.dayTime-6.2f)/1.2f,0.0f,1.0f);
        if (duskF>0.25f) {
            // 0.9.4 fix (device report "天上这些建模"): shafts were positioned
            // relative to the EYE, so 26m glowing slabs floated in the sky and
            // followed the camera. They are now anchored to fixed lamp posts
            // (world positions), shorter, and only near detailed streets.
            float shaft[4]={0.5f,0.38f,0.22f,1}; float warm[4]={1.0f,0.7f,0.4f,1};
            int drawn=0;
            for (const auto& lp : world.lamps) {
                if (drawn>=6) break;
                float dx=lp.x-eye.x, dz=lp.z-eye.z;
                if (dx*dx+dz*dz > 140.0f*140.0f) continue;
                drawBoxE(vp, Mat4::translation(lp.x,5.2f,lp.z)*Mat4::rotationZ(0.45f)*Mat4::scale(1.6f,9.0f,1.6f), shaft, TEX_NONE, 1.0f, 0.08f*duskF, warm);
                drawn++;
            }
        }
    }
    // 0.9.5 rain: wind-slanted streaks + ground splash rings + puddle
    // ripples. Budgets by tier (Engine already disables rain on smooth):
    // balanced 140 streaks / 14 rings, HD 260 / 26. Deterministic from
    // time (no per-frame state), volume follows the camera.
    if (st.rain) {
        float rc[4]={0.75f,0.85f,1.0f,1};
        int nStreak = st.qualityTier>=2 ? 260 : 140;
        float windX = 2.2f + std::sin(st.time*0.4f)*0.8f; // gusting slant
        for(int i=0;i<nStreak;i++){
            float rx=eye.x+((i*37)%44)-22.0f + std::fmod(st.time*windX + i*3.1f, 6.0f);
            float rz=eye.z+((i*53)%44)-22.0f;
            float ry=std::fmod((float)i*1.7f - st.time*15.0f, 13.0f); if(ry<0) ry+=13.0f;
            drawBox(vp, Mat4::translation(rx,ry,rz)*Mat4::rotationZ(0.16f)*Mat4::scale(0.025f,0.6f,0.025f), rc);
        }
        // splash rings + puddle ripples: expanding flat cylinders on the
        // ground plane around the camera, fading as they grow.
        int nRing = st.qualityTier>=2 ? 26 : 14;
        float ringC[4]={0.8f,0.9f,1.0f,1}; float ringE[4]={0.6f,0.75f,0.95f,1};
        for(int i=0;i<nRing;i++){
            float ph=std::fmod(st.time*1.4f + i*0.37f, 1.0f); // 0..1 life
            float gx=eye.x+((i*61)%36)-18.0f, gz=eye.z+((i*43)%36)-18.0f;
            float rr=0.15f+ph*0.85f;
            drawCylE(vp, Mat4::translation(gx,0.16f,gz)*Mat4::scale(rr,0.015f,rr), ringC, TEX_NONE, 0.35f*(1.0f-ph), ringE);
        }
    }
    for (const auto& d : world.doors) {
        float tint[4]={d.color.x,d.color.y,d.color.z,1};
        Mat4 m = Mat4::translation(d.hinge) * Mat4::rotationY(-d.angle) * Mat4::translation(d.width/2, d.height/2, 0) * Mat4::scale(d.width, d.height, 0.1f);
        drawBox(vp, m, tint);
    }
    // 0.9.3: animated harbour water — drifting foam stripes near the camera
    // (only over the harbour band |z|<500, culled to a 260m window; the static
    // foam lines at the beaches stay in the batch).
    if (std::abs(eye.z) < 620.0f) {
        float foam[4]={0.85f,0.92f,0.98f,1};
        for (int i=0;i<18;i++) {
            float fx = eye.x - 130.0f + ((i*47)%260) + std::sin(st.time*0.35f + i*1.7f)*4.0f;
            float fz = -470.0f + ((i*89)%940);
            if (std::abs(fz-eye.z) > 260.0f) continue;
            float wlen = 6.0f + (i%4)*3.0f;
            drawBox(vp, Mat4::translation(fx,0.09f,fz)*Mat4::scale(wlen,0.03f,0.5f), foam);
        }
    }
    // 0.9.3: seagulls — white body + flapping wings, circling over the harbour.
    // Positions are a pure function of time (no per-frame state); culled >420m.
    for (const auto& g : world.gulls) {
        float a = g.phase + st.time * g.speed;
        float gx = g.center.x + std::cos(a)*g.radius;
        float gz = g.center.z + std::sin(a)*g.radius;
        float gy = g.height + std::sin(st.time*0.9f + g.phase*3.0f)*1.6f;
        float dx=gx-eye.x, dz=gz-eye.z;
        if (dx*dx+dz*dz > 420.0f*420.0f) continue;
        float heading = std::atan2(-std::sin(a), std::cos(a)); // tangent of circle
        float flap = std::sin(st.time*9.0f + g.phase*5.0f) * 0.75f;
        float white[4]={0.95f,0.96f,0.97f,1}; float grey[4]={0.62f,0.66f,0.7f,1}; float beak[4]={1.0f,0.6f,0.15f,1};
        Mat4 gb = Mat4::translation(gx,gy,gz) * Mat4::rotationY(heading);
        drawBox(vp, gb*Mat4::scale(0.22f,0.16f,0.62f), white);                       // body
        drawBox(vp, gb*Mat4::translation(0,0.03f,0.4f)*Mat4::scale(0.09f,0.06f,0.16f), beak); // beak
        drawBox(vp, gb*Mat4::translation(0,0.06f,-0.38f)*Mat4::scale(0.26f,0.03f,0.2f), grey); // tail
        drawBox(vp, gb*Mat4::translation(-0.42f,0.05f,0)*Mat4::rotationZ(flap)*Mat4::scale(0.75f,0.03f,0.3f), grey);  // wings
        drawBox(vp, gb*Mat4::translation(0.42f,0.05f,0)*Mat4::rotationZ(-flap)*Mat4::scale(0.75f,0.03f,0.3f), grey);
    }
    // 0.9.3: discarded items in flight (small spinning boxes on an arc)
    for (const auto& t : world.tosses) {
        if (!t.active) continue;
        float tint[4]={0.9f,0.75f,0.35f,1};
        drawBox(vp, Mat4::translation(t.pos)*Mat4::rotationY(t.spin)*Mat4::rotationX(t.spin*0.7f)*Mat4::scale(0.34f,0.24f,0.34f), tint);
    }
    // 0.9.3: blood spray particles + fading ground decals (stylised, capped)
    // 0.9.4: particle kinds — 0 blood, 1 brass casing, 2 grey debris, 3 splash
    { float blood[4]={0.55f,0.06f,0.06f,1}; float brass[4]={0.85f,0.65f,0.2f,1};
      float debris[4]={0.45f,0.45f,0.48f,1}; float splash[4]={0.75f,0.88f,1.0f,1}; float dust[4]={0.8f,0.72f,0.55f,1};
      for (const auto& pt : world.particles) {
          const float* pc = pt.kind==1?brass:(pt.kind==2?debris:(pt.kind==3?splash:(pt.kind==4?dust:blood)));
          float sz = pt.kind==1?0.045f:0.09f;
          drawBox(vp, Mat4::translation(pt.pos)*Mat4::rotationY(pt.spin)*Mat4::scale(sz,sz,sz), pc);
      }
      for (const auto& dc : world.decals) {
          float fade = clampf(dc.life/20.0f,0.0f,1.0f);
          if (dc.kind==1) { // 0.9.4 tire skid mark: dark streak, fades out
              float sk[4]={0.05f,0.05f,0.06f,1};
              drawBox(vp, Mat4::translation(dc.pos)*Mat4::rotationY(dc.yaw)*Mat4::scale(0.22f,0.012f,dc.size), sk);
          } else {
              float dcCol[4]={0.3f+0.25f*fade,0.04f,0.04f,1};
              drawCyl(vp, Mat4::translation(dc.pos)*Mat4::scale(dc.size,0.015f,dc.size), dcCol, TEX_NONE);
          }
      } }
    // 0.9.4: dynamic props (crates/barrels/cones/bins), distance-culled 160m.
    // Rotation = yaw + tilt (knock-over); cones render as stacked shrinking
    // boxes, barrels as cylinders, crates/bins as textured boxes.
    for (const auto& pr : world.props) {
        float dx=pr.pos.x-eye.x, dz=pr.pos.z-eye.z;
        if (dx*dx+dz*dz > 160.0f*160.0f) continue;
        float tint[4]={pr.color[0],pr.color[1],pr.color[2],1};
        Mat4 pm = Mat4::translation(pr.pos.x, pr.pos.y+pr.half.y, pr.pos.z) * Mat4::rotationY(pr.yaw) * Mat4::rotationX(pr.tiltX) * Mat4::rotationZ(pr.tiltZ);
        if (pr.kind==1) { // barrel
            drawCyl(vp, pm*Mat4::scale(0.64f,0.9f,0.64f), tint, TEX_METAL);
            float band[4]={0.85f,0.85f,0.85f,1};
            drawCyl(vp, pm*Mat4::translation(0,0.12f,0)*Mat4::scale(0.66f,0.08f,0.66f), band, TEX_METAL);
        } else if (pr.kind==2) { // traffic cone: round tapered stack (0.9.5 cylinders)
            float white[4]={0.95f,0.95f,0.95f,1};
            drawBox(vp, pm*Mat4::translation(0,-0.32f,0)*Mat4::scale(0.44f,0.06f,0.44f), tint);
            drawCyl(vp, pm*Mat4::translation(0,-0.12f,0)*Mat4::scale(0.36f,0.36f,0.36f), tint, TEX_NONE);
            drawCyl(vp, pm*Mat4::translation(0,0.08f,0)*Mat4::scale(0.28f,0.12f,0.28f), white, TEX_NONE);
            drawCyl(vp, pm*Mat4::translation(0,0.26f,0)*Mat4::scale(0.18f,0.26f,0.18f), tint, TEX_NONE);
        } else if (pr.kind==3) { // bin: round body + lid (0.9.5 cylinders)
            drawCyl(vp, pm*Mat4::scale(0.72f,0.95f,0.72f), tint, TEX_METAL);
            float lid[4]={0.15f,0.15f,0.17f,1};
            drawCyl(vp, pm*Mat4::translation(0,0.52f,0)*Mat4::scale(0.78f,0.08f,0.78f), lid, TEX_METAL);
        } else { // crate: wood box + edge battens
            drawBoxTex(vp, pm*Mat4::scale(0.8f,0.8f,0.8f), tint, TEX_WOOD, 1.0f);
            float bat[4]={0.45f,0.33f,0.2f,1};
            drawBox(vp, pm*Mat4::translation(0,0.36f,0.41f)*Mat4::scale(0.82f,0.09f,0.03f), bat);
            drawBox(vp, pm*Mat4::translation(0,-0.36f,0.41f)*Mat4::scale(0.82f,0.09f,0.03f), bat);
        }
    }
    // 0.9.5 rounded static geometry (visual only, colliders stay AABB):
    // sphere canopies/bushes, cylinder bollards/hydrants/tanks/building
    // corners. Distance-culled at 180m like the other street detail.
    for (const auto& rd : world.rounds) {
        float dx=rd.pos.x-eye.x, dz=rd.pos.z-eye.z;
        if (dx*dx+dz*dz > 180.0f*180.0f) continue;
        Mat4 rm = Mat4::translation(rd.pos)*Mat4::scale(rd.scale.x,rd.scale.y,rd.scale.z);
        if (rd.kind==1) drawCylE(vp, rm, rd.color, TEX_NONE, rd.emissive, rd.color);
        else drawSphereE(vp, rm, rd.color, TEX_NONE, rd.emissive, rd.color);
    }
    for (const auto& v : world.vehicles) drawVehicle(vp, v);
    if (st.npcsEnabled && (world.policeCar.pos.x!=0 || world.policeCar.pos.z!=0)) drawVehicle(vp, world.policeCar);
    if (st.npcsEnabled) for (const auto& p : world.peds) drawPed(vp, p, st.time);
    for (const auto& m : world.mobs) drawMob(vp, m, st.time); // 0.9.9 flat-world mobs
    // 0.9.9 LAN: remote players as team-coloured humanoids + floating team marker.
    // (No text rendering in the GL pipeline; names are shown in the Java HUD list.)
    if (st.remotes) for (const auto& rp : *st.remotes) {
        if (rp.dead) continue;
        Ped pp; pp.pos={rp.x,rp.y,rp.z}; pp.yaw=rp.yaw; pp.alive=true; pp.down=false;
        pp.walkPhase = st.time*7.0f; pp.hostile=true; pp.team=rp.team; pp.steveStyle=true;
        if (rp.team==0){ pp.color[0]=0.15f; pp.color[1]=0.55f; pp.color[2]=0.9f; }   // A队 blue
        else { pp.color[0]=0.9f; pp.color[1]=0.45f; pp.color[2]=0.15f; }            // B队 orange
        drawPed(vp, pp, st.time);
        float mk[4]={pp.color[0],pp.color[1],pp.color[2],1};
        drawBox(vp, Mat4::translation(rp.x, rp.y+2.15f+std::sin(st.time*3.0f)*0.06f, rp.z)*Mat4::rotationY(st.time*1.5f)*Mat4::scale(0.28f,0.28f,0.28f), mk);
    }
    // loot crates (glowing-ish boxes)
    for (const auto& l : world.loots) {
        if(l.taken) continue;
        float tint[4]={1.0f,0.85f,0.3f,1};
        float bob=0.15f+0.08f*std::sin(st.time*3.0f+l.pos.x);
        drawBox(vp, Mat4::translation(l.pos.x,bob,l.pos.z)*Mat4::rotationY(st.time)*Mat4::scale(0.55f,0.55f,0.55f), tint);
    }
    // mission marker beam
    if (st.markerOn) {
        float tint[4]={1.0f,0.85f,0.2f,1};
        drawBox(vp, Mat4::translation(st.markerX,5.0f,st.markerZ)*Mat4::scale(0.6f,10.0f,0.6f), tint);
        drawBox(vp, Mat4::translation(st.markerX,0.2f,st.markerZ)*Mat4::scale(3.0f,0.15f,3.0f), tint);
    }
    // 0.9.3: user waypoint beam; 0.9.4: 300m tall + emissive so fog can't
    // wash it out across the 1km harbour (device: "标记点不显示"). Emissive
    // is added before the fog mix in the shader, so a high emissive value
    // still reads at distance. Plus a pulsing ground ring.
    if (st.wpOn) {
        float tint[4]={0.25f,0.9f,1.0f,1};
        float pulse = 0.5f + 0.5f*std::sin(st.time*2.2f);
        drawBoxE(vp, Mat4::translation(st.wpX,150.0f,st.wpZ)*Mat4::scale(2.0f,300.0f,2.0f), tint, TEX_NONE, 1.0f, 3.0f, tint);
        drawBoxE(vp, Mat4::translation(st.wpX,0.25f,st.wpZ)*Mat4::scale(4.0f+pulse*3.0f,0.18f,4.0f+pulse*3.0f), tint, TEX_NONE, 1.0f, 2.0f, tint);
    }
    // character from skeleton (third person only; FP hides body)
    if (!st.driving && !st.firstPerson) {
        Mat4 root = Mat4::translation(st.playerPos) * Mat4::rotationY(st.playerYaw) * Mat4::scale(st.playerScale,st.playerScale,st.playerScale); // 0.9.8 admin size
        for (const auto& b : skel.bones())
            if (b.name=="head") // 0.9.5 round head (0.9.7: realistic 0.155x0.235x0.19 proportions)
                drawSphere(vp, root * b.world * Mat4::translation(b.partOffset) * Mat4::scale(b.partScale.x*1.05f,b.partScale.y*1.05f,b.partScale.z*1.05f), b.color, TEX_NONE);
            else {
                drawBox(vp, root * b.world * Mat4::translation(b.partOffset) * Mat4::scale(b.partScale.x,b.partScale.y,b.partScale.z), b.color);
                // 0.9.7 rounded joints (elbows/knees/wrists) so limbs read as capsules
                if (b.name=="foreL"||b.name=="foreR"||b.name=="shinL"||b.name=="shinR"||b.name=="handL"||b.name=="handR")
                    drawSphere(vp, root * b.world * Mat4::scale(0.11f,0.11f,0.11f), b.color, TEX_NONE);
            }
        // 0.8: cap + backpack on the TP character
        float capC[4]={0.12f,0.12f,0.16f,1}; float packC[4]={0.22f,0.24f,0.3f,1};
        for (const auto& b : skel.bones()) {
            if (b.name=="head") { // 0.9.7 cap resized to the new head proportions
                drawBox(vp, root * b.world * Mat4::translation(0,0.21f,0) * Mat4::scale(0.20f,0.07f,0.22f), capC);
                drawBox(vp, root * b.world * Mat4::translation(0,0.18f,0.14f) * Mat4::scale(0.16f,0.03f,0.10f), capC);
            }
            if (b.name=="spine")
                drawBox(vp, root * b.world * Mat4::translation(0,0.18f,-0.18f) * Mat4::scale(0.30f,0.40f,0.14f), packC);
        }
        // 0.9.3: phone in hand (third person) when the phone is raised
        if (st.phoneOut) {
            float phC[4]={0.05f,0.05f,0.07f,1}; float scC[4]={0.35f,0.75f,1.0f,1};
            for (const auto& b : skel.bones()) if (b.name=="foreR") {
                Mat4 pm = root * b.world * Mat4::translation(0,-0.42f,0.1f) * Mat4::rotationX(-0.9f);
                drawBox(vp, pm * Mat4::scale(0.09f,0.17f,0.015f), phC);
                drawBox(vp, pm * Mat4::translation(0,0,-0.009f) * Mat4::scale(0.075f,0.15f,0.004f), scC);
            }
        }
    }
    // FP view-model gun (multi-part, camera space, no roll)
    if (st.firstPerson && !st.driving) {
        float cp=std::cos(st.fpPitch), sp=std::sin(st.fpPitch);
        Vec3 fwd{std::sin(st.camYaw)*cp, sp, std::cos(st.camYaw)*cp};
        Vec3 right{-std::cos(st.camYaw),0,std::sin(st.camYaw)}; // R = cross(F,up) in NOVA convention
        Vec3 upv = cross(right, fwd);
        float adsShift = st.ads?0.0f:0.26f;
        float bob = std::sin(st.time*8.0f)*0.008f;
        // 0.9.3 pickup dip: arms+gun reach down toward the loot (sin curve)
        float dip = st.pickupT>=0.0f ? std::sin(std::min(st.pickupT,1.0f)*3.14159f) : 0.0f;
        Vec3 gp = eye + fwd*(0.6f-st.gunKick+dip*0.18f) + right*adsShift + upv*(-0.22f+bob-dip*0.3f);
        Mat4 gunBase = Mat4::translation(gp) * Mat4::rotationY(st.camYaw) * Mat4::rotationX(-st.fpPitch);
        // 0.9.4: viewmodel parts are self-lit (emissive fill) so the gun reads
        // as a gun at night instead of a dark slab (device screenshot). dvm =
        // draw viewmodel box with emissive tint.
        auto dvm = [&](const Mat4& m, const float* c){ drawBoxE(vp, m, c, TEX_NONE, 1.0f, 0.28f, c); };
        // 0.9.5: darker two-tone + lower self-lit fill (0.45 washed the gun
        // to flat grey in the device screenshot); tan furniture for M4A1.
        float dark[4]={0.15f,0.15f,0.17f,1}; float mid[4]={0.42f,0.44f,0.48f,1};
        float wood[4]={0.5f,0.33f,0.17f,1}; float tan[4]={0.62f,0.5f,0.33f,1};
        float glove[4]={0.35f,0.3f,0.24f,1}; float steel[4]={0.7f,0.73f,0.77f,1};
        int wi=st.weaponIdx; // 0 akm 1 m4a1 2 mp5 3 s12k 4 mosin 5 pistol 6 knife
        // 0.9.3 first-person arms/hands: skin-tone hands + outfit sleeves.
        float skin[4]={0.85f,0.62f,0.45f,1}; float sleeve[4]={0.2f,0.3f,0.55f,1};
        auto armR=[&](float hx,float hy,float hz){ // right hand at grip + forearm toward camera
            dvm(gunBase*Mat4::translation(hx,hy,hz)*Mat4::scale(0.075f,0.075f,0.11f), skin);
            dvm(gunBase*Mat4::translation(hx+0.02f,hy-0.13f,hz-0.22f)*Mat4::rotationX(0.5f)*Mat4::scale(0.07f,0.09f,0.42f), sleeve);
        };
        auto armL=[&](float hx,float hy,float hz){ // left hand (handguard / support) + forearm
            dvm(gunBase*Mat4::translation(hx,hy,hz)*Mat4::scale(0.075f,0.075f,0.11f), skin);
            dvm(gunBase*Mat4::translation(hx-0.03f,hy-0.14f,hz-0.2f)*Mat4::rotationX(0.55f)*Mat4::scale(0.07f,0.09f,0.4f), sleeve);
        };
        // 0.9.9: glTF gun viewmodel (CC0 Quaternius) when available for this
        // weapon; procedural gun below stays as fallback. Phone and gun are
        // mutually exclusive (Engine stows the phone on weapon swap/fire).
        bool gltfGun = !st.phoneOut && drawGltfViewmodel(vp, gunBase, st);
        if (gltfGun) {
            armR(0,-0.08f,-0.05f); armL(0,-0.06f,0.3f); // hands on the glTF gun
            if (st.gunKick>0.015f) { float fl[4]={1.4f,1.1f,0.4f,1}; dvm(gunBase*Mat4::translation(0,0.01f,0.62f)*Mat4::scale(0.16f,0.16f,0.16f), fl); }
        } else if (st.phoneOut) { // 0.9.3 phone viewmodel; 0.9.4: held lower + screen shows mini app grid
            float phB[4]={0.08f,0.08f,0.1f,1}; float scr[4]={0.16f,0.3f,0.55f,1};
            // held low-centre (was floating mid-screen as a cyan board)
            dvm(gunBase*Mat4::translation(0.0f,-0.1f,0.42f)*Mat4::scale(0.1f,0.19f,0.015f), phB);
            drawBoxE(vp, gunBase*Mat4::translation(0.0f,-0.1f,0.41f)*Mat4::scale(0.086f,0.17f,0.004f), scr, TEX_NONE, 1.0f, 0.55f, scr);
            // mini NOVA OS home screen: status bar + 4x3 app icons + dock
            float bar[4]={0.9f,0.92f,0.95f,1};
            drawBoxE(vp, gunBase*Mat4::translation(0.0f,-0.028f,0.407f)*Mat4::scale(0.08f,0.012f,0.002f), bar, TEX_NONE, 1.0f, 0.8f, bar);
            static const float IC[12][3]={{0.3f,0.8f,0.4f},{0.95f,0.6f,0.2f},{0.35f,0.6f,1.0f},{0.9f,0.35f,0.4f},
                                          {0.6f,0.45f,0.95f},{0.25f,0.75f,0.85f},{0.95f,0.8f,0.3f},{0.5f,0.85f,0.5f},
                                          {0.85f,0.5f,0.75f},{0.4f,0.55f,0.95f},{0.95f,0.45f,0.3f},{0.55f,0.6f,0.65f}};
            for (int r=0;r<3;r++) for (int c=0;c<4;c++) {
                float ic[4]={IC[r*4+c][0],IC[r*4+c][1],IC[r*4+c][2],1};
                drawBoxE(vp, gunBase*Mat4::translation(-0.03f+c*0.02f,-0.06f-r*0.028f,0.407f)*Mat4::scale(0.014f,0.014f,0.002f), ic, TEX_NONE, 1.0f, 0.8f, ic);
            }
            dvm(gunBase*Mat4::translation(-0.045f,-0.21f,0.42f)*Mat4::scale(0.06f,0.07f,0.05f), skin);
            dvm(gunBase*Mat4::translation(0.045f,-0.21f,0.42f)*Mat4::scale(0.06f,0.07f,0.05f), skin);
            dvm(gunBase*Mat4::translation(-0.06f,-0.32f,0.24f)*Mat4::rotationX(0.5f)*Mat4::scale(0.06f,0.08f,0.36f), sleeve);
            dvm(gunBase*Mat4::translation(0.06f,-0.32f,0.24f)*Mat4::rotationX(0.5f)*Mat4::scale(0.06f,0.08f,0.36f), sleeve);
        } else if(wi==6){ // knife
            dvm(gunBase*Mat4::translation(0,-0.02f,0.02f)*Mat4::scale(0.04f,0.05f,0.16f), dark);
            dvm(gunBase*Mat4::translation(0,0.0f,0.22f)*Mat4::scale(0.015f,0.06f,0.26f), steel);
            dvm(gunBase*Mat4::translation(0,-0.06f,-0.04f)*Mat4::scale(0.07f,0.08f,0.12f), glove);
            armR(0,-0.06f,-0.04f); // 0.9.3 visible hand+forearm
            dvm(gunBase*Mat4::translation(0,-0.01f,0.1f)*Mat4::scale(0.07f,0.07f,0.03f), mid); // guard (0.8)
            dvm(gunBase*Mat4::translation(0.009f,0.0f,0.22f)*Mat4::scale(0.002f,0.02f,0.2f), dark); // fuller line
        } else if(wi==5){ // pistol
            dvm(gunBase*Mat4::translation(0,0.02f,0.1f)*Mat4::scale(0.055f,0.07f,0.24f), dark);
            dvm(gunBase*Mat4::translation(0,-0.09f,0.0f)*Mat4::scale(0.05f,0.16f,0.07f), mid);
            dvm(gunBase*Mat4::translation(0,-0.05f,-0.02f)*Mat4::scale(0.07f,0.09f,0.1f), glove);
            armR(0,-0.05f,-0.02f); armL(0,-0.14f,-0.02f); // 0.9.3 two-hand grip
            dvm(gunBase*Mat4::translation(0,0.02f,-0.02f)*Mat4::scale(0.06f,0.05f,0.03f), mid); // slide serrations (0.8)
            dvm(gunBase*Mat4::translation(0,0.02f,0.03f)*Mat4::scale(0.06f,0.05f,0.02f), mid);
            { float dot[4]={0.3f,1.2f,0.4f,1}; float grn[4]={0.3f,1.0f,0.4f,1};
              drawBoxE(vp, gunBase*Mat4::translation(0,0.07f,0.2f)*Mat4::scale(0.012f,0.02f,0.012f), dot, TEX_NONE, 1.0f, 1.2f, grn); } // fiber front sight
            if (st.gunKick>0.015f) { float fl[4]={1.4f,1.1f,0.4f,1}; dvm(gunBase*Mat4::translation(0,0.02f,0.28f)*Mat4::scale(0.12f,0.12f,0.12f), fl); }
        } else {
            float blen = wi==4?0.62f:(wi==2?0.22f:(wi==3?0.34f:0.3f));
            float bw = wi==3?0.1f:0.06f;
            dvm(gunBase*Mat4::translation(0,0,0.05f)*Mat4::scale(0.09f,0.13f,0.42f), wi==0?wood:dark); // receiver
            // 0.9.5: round barrel (cylinder along Z) + handguard block; M4A1 tan furniture
            drawCylE(vp, gunBase*Mat4::translation(0,0.02f,0.3f+blen/2)*Mat4::rotationX(1.5708f)*Mat4::scale(0.045f,blen,0.045f), dark, TEX_NONE, 0.28f, dark);
            dvm(gunBase*Mat4::translation(0,0.0f,0.28f)*Mat4::scale(bw+0.02f,0.085f,0.3f), wi==1?tan:(wi==0?wood:mid)); // handguard
            dvm(gunBase*Mat4::translation(0,-0.11f,0.02f)*Mat4::scale(0.07f,0.16f,0.1f), wi==0?wood:(wi==1?tan:mid)); // mag
            dvm(gunBase*Mat4::translation(0,0.09f,0.05f)*Mat4::scale(0.05f,0.06f,0.12f), dark);          // sight
            dvm(gunBase*Mat4::translation(0,-0.02f,-0.22f)*Mat4::scale(0.08f,0.1f,0.18f), wi==0||wi==4?wood:dark); // stock
            dvm(gunBase*Mat4::translation(0,-0.1f,-0.06f)*Mat4::scale(0.06f,0.12f,0.07f), dark);          // grip
            dvm(gunBase*Mat4::translation(0,-0.07f,-0.05f)*Mat4::scale(0.08f,0.08f,0.11f), glove);        // hand
            armR(0,-0.08f,-0.05f); armL(0,-0.06f,0.3f); // 0.9.3 grip hand + handguard hand with forearms
            if(wi==4) drawCylE(vp, gunBase*Mat4::translation(0,0.13f,0.08f)*Mat4::rotationX(1.5708f)*Mat4::scale(0.05f,0.3f,0.05f), dark, TEX_NONE, 0.28f, dark); // round scope tube
            if(wi==3) dvm(gunBase*Mat4::translation(0,-0.05f,0.3f)*Mat4::scale(0.09f,0.09f,0.2f), wood);  // pump
            if(wi==2) dvm(gunBase*Mat4::translation(0,0.01f,0.52f)*Mat4::scale(0.05f,0.05f,0.16f), dark); // suppressor-ish
            // 0.8 per-gun details
            if(wi==0){ // AKM: gas tube, front sight post, muzzle brake, charging handle
                dvm(gunBase*Mat4::translation(0,0.06f,0.3f)*Mat4::scale(0.04f,0.04f,0.28f), wood);
                dvm(gunBase*Mat4::translation(0,0.07f,0.52f)*Mat4::scale(0.02f,0.06f,0.03f), dark);
                dvm(gunBase*Mat4::translation(0,0.01f,0.58f)*Mat4::scale(0.07f,0.09f,0.06f), mid);
                dvm(gunBase*Mat4::translation(0.05f,0.02f,0.12f)*Mat4::scale(0.03f,0.03f,0.08f), steel);
            }
            if(wi==1){ // M4A1: carry handle + front triangle sight
                dvm(gunBase*Mat4::translation(0,0.11f,0.02f)*Mat4::scale(0.05f,0.05f,0.26f), dark);
                dvm(gunBase*Mat4::translation(0,0.08f,0.42f)*Mat4::scale(0.02f,0.07f,0.04f), dark);
                dvm(gunBase*Mat4::translation(0,0.01f,0.56f)*Mat4::scale(0.06f,0.08f,0.05f), mid); // birdcage
            }
            if(wi==2){ // MP5: front grip + rear diopter
                dvm(gunBase*Mat4::translation(0,-0.09f,0.3f)*Mat4::scale(0.05f,0.1f,0.06f), dark);
                dvm(gunBase*Mat4::translation(0,0.09f,-0.06f)*Mat4::scale(0.05f,0.05f,0.06f), dark);
            }
            if(wi==3){ // S12K: heat-shield vents + bead sight
                for(int vi=0;vi<3;vi++) dvm(gunBase*Mat4::translation(0,0.055f,0.34f+vi*0.09f)*Mat4::scale(0.06f,0.02f,0.05f), dark);
                dvm(gunBase*Mat4::translation(0,0.06f,0.6f)*Mat4::scale(0.015f,0.03f,0.015f), steel);
            }
            if(wi==4){ // Mosin: bolt handle + bayonet lug
                dvm(gunBase*Mat4::translation(0.06f,0.0f,0.06f)*Mat4::scale(0.04f,0.03f,0.1f), steel);
                dvm(gunBase*Mat4::translation(0,-0.04f,0.8f)*Mat4::scale(0.03f,0.04f,0.08f), dark);
            }
            { float dot[4]={1.2f,0.3f,0.3f,1}; float red[4]={1.0f,0.25f,0.25f,1}; // red front-sight dot (all rifles)
              float fz = wi==4?0.86f:(wi==2?0.58f:0.55f);
              drawBoxE(vp, gunBase*Mat4::translation(0,0.1f,fz)*Mat4::scale(0.012f,0.02f,0.012f), dot, TEX_NONE, 1.0f, 1.1f, red); }
            if (st.gunKick>0.015f) { float fl[4]={1.4f,1.1f,0.4f,1}; dvm(gunBase*Mat4::translation(0,0.01f,0.3f+blen)*Mat4::scale(0.16f,0.16f,0.16f), fl); }
        }
    }
    if(st.chunkDebug) drawChunkDebug(vp,st); // 0.9.6 tier overlay in HK game too
    } // end HK world draw (skipped in CGTE demo modes)
    // --- MSAA resolve into sceneTex ---
    if (useMsaa) {
        glBindFramebuffer(GL_READ_FRAMEBUFFER,msaaFbo_);
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER,sceneFbo_);
        glBlitFramebuffer(0,0,width_,height_,0,0,width_,height_,GL_COLOR_BUFFER_BIT,GL_NEAREST);
        glBindFramebuffer(GL_FRAMEBUFFER,0);
    }
    // --- blur (real background blur for glass) ---
    if (st.glassBlur) {
        blurPass(sceneTex_, blurFbo_, blurW_, blurH_, 1.0f/blurW_, 0);
        blurPass(blurTex_, blurFbo2_, blurW_, blurH_, 0, 1.0f/blurH_);
    }
    // --- blit scene + glass HUD to screen ---
    glBindFramebuffer(GL_FRAMEBUFFER,0); glViewport(0,0,width_,height_);
    glDisable(GL_DEPTH_TEST); glDisable(GL_BLEND);
    blit(sceneTex_);
    glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    float t = st.time;
    // 0.5 fix: NO full-size GL glass panels here. Java HUD panels are content-sized
    // (wrap_content + padding, same proportions as EXTRACTION Java v0.4.0); the old
    // fixed-fraction GL quads showed as huge EMPTY rectangles covering half the screen.
    // Only a slim FPS bar remains (top-left, under the Java minimap is avoided: place at very top edge).
    float fw = clampf(st.fps/120.0f,0.02f,1.0f)*0.12f;
    drawGlass(.44f,.975f,fw,.012f, .3f,.95f,.5f,.55f, t, false);
    // FP crosshair + hitmarker
    if (st.firstPerson && st.showCrosshair && !st.driving) {
        float a = st.ads?0.35f:0.85f;
        drawGlass(.497f,.47f,.006f,.06f, 1,1,1,a, t, false);
        drawGlass(.485f,.497f,.03f,.006f, 1,1,1,a, t, false);
        if (st.hitmark>0.05f) drawGlass(.49f,.49f,.02f,.02f, 1,0.3f,0.2f,st.hitmark, t, false);
    }
    // damage vignette (red glass full-screen, alpha by dmgFlash)
    if (st.dmgFlash>0.02f) drawGlass(0,0,1,1, 0.9f,0.1f,0.08f, st.dmgFlash*0.45f, t, false);
    glDisable(GL_BLEND);
    // No eglSwapBuffers: GLSurfaceView swaps after onDrawFrame returns.
}
void Renderer::invalidateWorldBatches(){
    for(auto& g: batches_){ if(g.vbo) glDeleteBuffers(1,&g.vbo); if(g.vao) glDeleteVertexArrays(1,&g.vao); }
    batches_.clear(); batchBuilt_=false; batchFailed_=false;
    if(arenaVoxelBuf_.vbo) glDeleteBuffers(1,&arenaVoxelBuf_.vbo);
    if(arenaVoxelBuf_.vao) glDeleteVertexArrays(1,&arenaVoxelBuf_.vao);
    arenaVoxelBuf_={}; arenaVoxelBufBuilt_=false; arenaVoxelVerSeen_=-1;
    gltfVerSeen_=-1; // world instances change with the map -> rebuild glTF GPU groups
}
void Renderer::shutdown(){
    ready_=false;
    GLuint progs[]={sceneProg_,blurProg_,glassProg_,blitProg_,skyProg_,batchProg_};
    for(int i=0;i<6;i++) if(progs[i]) glDeleteProgram(progs[i]);
    for(auto& g: batches_){ if(g.vbo) glDeleteBuffers(1,&g.vbo); if(g.vao) glDeleteVertexArrays(1,&g.vao); }
    batches_.clear(); batchBuilt_=false;
    GLuint texs[]={sceneTex_,blurTex_,blurTex2_}; glDeleteTextures(3,texs);
    glDeleteTextures(TEX_COUNT,tex_);
    GLuint fbos[]={sceneFbo_,blurFbo_,blurFbo2_,msaaFbo_}; glDeleteFramebuffers(4,fbos);
    GLuint rbs[]={sceneDepth_,msaaColor_,msaaDepth_}; glDeleteRenderbuffers(3,rbs);
    if(cubeVbo_) glDeleteBuffers(1,&cubeVbo_); if(quadVbo_) glDeleteBuffers(1,&quadVbo_); if(cylVbo_) glDeleteBuffers(1,&cylVbo_);
    if(cubeVao_) glDeleteVertexArrays(1,&cubeVao_); if(quadVao_) glDeleteVertexArrays(1,&quadVao_); if(cylVao_) glDeleteVertexArrays(1,&cylVao_);
    sceneProg_=blurProg_=glassProg_=blitProg_=skyProg_=0;
    sceneTex_=blurTex_=blurTex2_=sceneFbo_=blurFbo_=blurFbo2_=sceneDepth_=msaaFbo_=msaaColor_=msaaDepth_=0;
    cubeVao_=cubeVbo_=quadVao_=quadVbo_=cylVao_=cylVbo_=0; rboxVao_=rboxVbo_=0; rboxCount_=0; // 0.9.7
    for(int i=0;i<TEX_COUNT;i++) tex_[i]=0;
    // 0.9.9 pre-delivery scan fix: glTF GPU buffers/textures were leaked on
    // context loss (stale texture ids after re-init). Free them all.
    for(auto& g: gltfWorld_){ if(g.g.vbo) glDeleteBuffers(1,&g.g.vbo); if(g.g.vao) glDeleteVertexArrays(1,&g.g.vao); }
    gltfWorld_.clear();
    for(auto& kv: gltfView_) for(auto& g: kv.second){ if(g.g.vbo) glDeleteBuffers(1,&g.g.vbo); if(g.g.vao) glDeleteVertexArrays(1,&g.g.vao); }
    gltfView_.clear();
    for(auto& kv: gltfTexCache_) if(kv.second) glDeleteTextures(1,&kv.second);
    gltfTexCache_.clear(); gltfVerSeen_=-1;
    if(arenaVoxelBuf_.vbo) glDeleteBuffers(1,&arenaVoxelBuf_.vbo);
    if(arenaVoxelBuf_.vao) glDeleteVertexArrays(1,&arenaVoxelBuf_.vao);
    arenaVoxelBuf_={}; arenaVoxelBufBuilt_=false; arenaVoxelVerSeen_=-1;
}
}
