#include "Renderer.h"
#include "Math.h"
#include <android/log.h>
#include <vector>
#include <cmath>
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR,"NOVA_ENGINE",__VA_ARGS__)
namespace nova {
static GLuint compile(GLenum type,const char* src){GLuint s=glCreateShader(type);glShaderSource(s,1,&src,nullptr);glCompileShader(s);GLint ok=0;glGetShaderiv(s,GL_COMPILE_STATUS,&ok);if(!ok){char log[1024];glGetShaderInfoLog(s,sizeof(log),nullptr,log);LOGE("Shader: %s",log);glDeleteShader(s);return 0;}return s;}
static GLuint program(const char* vs,const char* fs){GLuint a=compile(GL_VERTEX_SHADER,vs),b=compile(GL_FRAGMENT_SHADER,fs);if(!a||!b)return 0;GLuint p=glCreateProgram();glAttachShader(p,a);glAttachShader(p,b);glLinkProgram(p);glDeleteShader(a);glDeleteShader(b);GLint ok=0;glGetProgramiv(p,GL_LINK_STATUS,&ok);if(!ok){char log[1024];glGetProgramInfoLog(p,sizeof(log),nullptr,log);LOGE("Link: %s",log);glDeleteProgram(p);return 0;}return p;}
static const char* sceneVS="#version 300 es\nlayout(location=0) in vec3 aPos; uniform mat4 uMVP; void main(){gl_Position=uMVP*vec4(aPos,1.0);}";
static const char* sceneFS="#version 300 es\nprecision highp float; uniform vec4 uTint; out vec4 frag; void main(){float light=0.78+0.22*max(0.0,gl_FragCoord.z);frag=vec4(uTint.rgb*light,uTint.a);}";
static const char* glassVS="#version 300 es\nlayout(location=0) in vec2 aPos; out vec2 uv; void main(){uv=aPos*0.5+0.5;gl_Position=vec4(aPos,0.0,1.0);}";
static const char* glassFS="#version 300 es\nprecision highp float; in vec2 uv; uniform vec4 uRect; uniform vec4 uColor; uniform float uTime; out vec4 frag; float sdRoundBox(vec2 p,vec2 b,float r){vec2 q=abs(p)-b+vec2(r);return length(max(q,0.0))+min(max(q.x,q.y),0.0)-r;} void main(){vec2 p=(uv-uRect.xy)/uRect.zw-0.5;float d=sdRoundBox(p,vec2(0.5),0.12);float aa=fwidth(d)*1.4;float mask=1.0-smoothstep(-aa,aa,d);if(mask<0.01)discard;float edge=1.0-smoothstep(0.0,0.045,abs(d));float sweep=0.5+0.5*sin((uv.x*2.3+uv.y*1.2)*6.0+uTime*0.45);vec3 tint=uColor.rgb*(0.92+0.08*sweep);float alpha=uColor.a+edge*0.22;frag=vec4(tint+vec3(0.22,0.32,0.42)*edge,alpha*mask);}";
static const float cube[]={
-.5f,-.5f,.5f,.5f,-.5f,.5f,.5f,.5f,.5f,-.5f,-.5f,.5f,.5f,.5f,.5f,-.5f,.5f,.5f,
.5f,-.5f,-.5f,-.5f,-.5f,-.5f,-.5f,.5f,-.5f,.5f,-.5f,-.5f,-.5f,.5f,-.5f,.5f,.5f,-.5f,
-.5f,-.5f,-.5f,-.5f,-.5f,.5f,-.5f,.5f,.5f,-.5f,-.5f,-.5f,-.5f,.5f,.5f,-.5f,.5f,-.5f,
.5f,-.5f,.5f,.5f,-.5f,-.5f,.5f,.5f,-.5f,.5f,-.5f,.5f,.5f,.5f,-.5f,.5f,.5f,.5f,
-.5f,.5f,.5f,.5f,.5f,.5f,.5f,.5f,-.5f,-.5f,.5f,.5f,.5f,.5f,-.5f,-.5f,.5f,-.5f,
-.5f,-.5f,-.5f,.5f,-.5f,-.5f,.5f,-.5f,.5f,-.5f,-.5f,-.5f,.5f,-.5f,.5f,-.5f,-.5f,.5f};
bool Renderer::initialize(ANativeWindow* window){display_=eglGetDisplay(EGL_DEFAULT_DISPLAY);if(display_==EGL_NO_DISPLAY||!eglInitialize(display_,nullptr,nullptr)){LOGE("egl init failed");return false;}const EGLint ca[]={EGL_RENDERABLE_TYPE,EGL_OPENGL_ES3_BIT,EGL_SURFACE_TYPE,EGL_WINDOW_BIT,EGL_RED_SIZE,8,EGL_GREEN_SIZE,8,EGL_BLUE_SIZE,8,EGL_ALPHA_SIZE,8,EGL_DEPTH_SIZE,24,EGL_NONE};EGLConfig cfg{};EGLint n=0;if(!eglChooseConfig(display_,ca,&cfg,1,&n)||n<1){shutdown();return false;}const EGLint ctx[]={EGL_CONTEXT_CLIENT_VERSION,3,EGL_NONE};context_=eglCreateContext(display_,cfg,EGL_NO_CONTEXT,ctx);surface_=eglCreateWindowSurface(display_,cfg,window,nullptr);if(context_==EGL_NO_CONTEXT||surface_==EGL_NO_SURFACE||!eglMakeCurrent(display_,surface_,surface_,context_)){shutdown();return false;}sceneProgram_=program(sceneVS,sceneFS);glassProgram_=program(glassVS,glassFS);if(!sceneProgram_||!glassProgram_){shutdown();return false;}sceneMvp_=glGetUniformLocation(sceneProgram_,"uMVP");sceneTint_=glGetUniformLocation(sceneProgram_,"uTint");glassRect_=glGetUniformLocation(glassProgram_,"uRect");glassColor_=glGetUniformLocation(glassProgram_,"uColor");glassTime_=glGetUniformLocation(glassProgram_,"uTime");glGenBuffers(1,&vbo_);glBindBuffer(GL_ARRAY_BUFFER,vbo_);glBufferData(GL_ARRAY_BUFFER,sizeof(cube),cube,GL_STATIC_DRAW);width_=ANativeWindow_getWidth(window);height_=ANativeWindow_getHeight(window);glViewport(0,0,width_,height_);glEnable(GL_DEPTH_TEST);ready_=true;return true;}
void Renderer::resize(int w,int h){width_=w;height_=h;if(ready_)glViewport(0,0,w,h);}
void Renderer::drawBox(const float* mvp,const float* tint){glUseProgram(sceneProgram_);glUniformMatrix4fv(sceneMvp_,1,GL_FALSE,mvp);glUniform4fv(sceneTint_,1,tint);glBindBuffer(GL_ARRAY_BUFFER,vbo_);glEnableVertexAttribArray(0);glVertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,3*sizeof(float),nullptr);glDrawArrays(GL_TRIANGLES,0,36);}
void Renderer::drawGlass(float x,float y,float w,float h,float radius,float r,float g,float b,float a,float t){(void)radius;static const float q[]={-1,-1,1,-1,-1,1,1,-1,1,1,-1,1};glUseProgram(glassProgram_);glBindBuffer(GL_ARRAY_BUFFER,vbo_);glBufferData(GL_ARRAY_BUFFER,sizeof(q),q,GL_DYNAMIC_DRAW);glEnableVertexAttribArray(0);glVertexAttribPointer(0,2,GL_FLOAT,GL_FALSE,0,nullptr);glUniform4f(glassRect_,x,y,w,h);glUniform4f(glassColor_,r,g,b,a);glUniform1f(glassTime_,t);glDrawArrays(GL_TRIANGLES,0,6);}
void Renderer::render(float t,float px,float pz,float jump,bool moving){if(!ready_)return;glEnable(GL_DEPTH_TEST);glDisable(GL_BLEND);glClearColor(0.018f,0.035f,0.075f,1);glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);float aspect=height_>0?float(width_)/height_:1;Mat4 proj=Mat4::perspective(0.82f,aspect,0.1f,80.0f);Mat4 view=lookAt(Vec3(px+5.4f,5.0f,pz+7.5f),Vec3(px,0.9f,pz),Vec3(0,1,0));Mat4 vp=proj*view;
 float ground[]={0.10f,0.18f,0.25f,1};Mat4 gm=vp*Mat4::translation(0,-0.12f,0)*Mat4::scale(18,.18f,18);drawBox(gm.m,ground);
 // Low-poly articulated character; limb phase is driven by the movement state.
 float phase=moving?std::sin(t*9.0f):0.0f;float bob=moving?std::fabs(std::sin(t*9.0f))*.045f:std::sin(t*1.5f)*.012f;float baseY=jump+bob;
 float skin[]={0.88f,0.69f,0.52f,1},shirt[]={0.12f,0.62f,0.78f,1},pants[]={0.12f,0.19f,0.31f,1},shoe[]={0.045f,0.06f,0.09f,1};
 auto box=[&](Mat4 model,const float* c){Mat4 m=vp*Mat4::translation(px,baseY,pz)*model;drawBox(m.m,c);};
 box(Mat4::translation(0,1.15f,0)*Mat4::scale(.58f,.78f,.32f),shirt);box(Mat4::translation(0,1.78f,0)*Mat4::scale(.38f,.38f,.36f),skin);
 box(Mat4::translation(-.39f,1.18f,0)*Mat4::rotationZ(phase*.48f)*Mat4::translation(0,-.27f,0)*Mat4::scale(.19f,.62f,.2f),skin);
 box(Mat4::translation(.39f,1.18f,0)*Mat4::rotationZ(-phase*.48f)*Mat4::translation(0,-.27f,0)*Mat4::scale(.19f,.62f,.2f),skin);
 box(Mat4::translation(-.17f,.61f,0)*Mat4::rotationX(phase*.65f)*Mat4::translation(0,-.28f,0)*Mat4::scale(.23f,.66f,.25f),pants);
 box(Mat4::translation(.17f,.61f,0)*Mat4::rotationX(-phase*.65f)*Mat4::translation(0,-.28f,0)*Mat4::scale(.23f,.66f,.25f),pants);
 box(Mat4::translation(-.17f,.13f,.08f)*Mat4::scale(.25f,.16f,.4f),shoe);box(Mat4::translation(.17f,.13f,.08f)*Mat4::scale(.25f,.16f,.4f),shoe);
 glDisable(GL_DEPTH_TEST);glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
 // Frosted-glass inspired HUD: translucent layered surfaces, luminous rims and animated specular sweep.
 drawGlass(.035f,.78f,.34f,.16f,.08f,.55f,.78f,.94f,.18f,t);drawGlass(.035f,.78f,.34f,.16f,.08f,.80f,.91f,1.0f,.08f,t+1.1f);
 drawGlass(.70f,.78f,.265f,.16f,.08f,.56f,.78f,.94f,.20f,t+.4f);
 drawGlass(.035f,.055f,.31f,.19f,.08f,.48f,.73f,.91f,.19f,t+.8f);
 drawGlass(.365f,.055f,.27f,.19f,.08f,.49f,.76f,.94f,.17f,t+1.6f);
 drawGlass(.70f,.055f,.265f,.19f,.08f,.53f,.78f,.96f,.20f,t+2.2f);
 glDisable(GL_BLEND);eglSwapBuffers(display_,surface_);}
void Renderer::shutdown(){ready_=false;if(display_!=EGL_NO_DISPLAY){eglMakeCurrent(display_,EGL_NO_SURFACE,EGL_NO_SURFACE,EGL_NO_CONTEXT);if(sceneProgram_)glDeleteProgram(sceneProgram_);if(glassProgram_)glDeleteProgram(glassProgram_);if(vbo_)glDeleteBuffers(1,&vbo_);if(context_!=EGL_NO_CONTEXT)eglDestroyContext(display_,context_);if(surface_!=EGL_NO_SURFACE)eglDestroySurface(display_,surface_);eglTerminate(display_);}sceneProgram_=glassProgram_=vbo_=0;display_=EGL_NO_DISPLAY;surface_=EGL_NO_SURFACE;context_=EGL_NO_CONTEXT;}
}
