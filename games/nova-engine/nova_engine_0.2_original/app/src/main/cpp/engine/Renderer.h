#pragma once
#include <EGL/egl.h>
#include <android/native_window.h>
#include <GLES3/gl3.h>
namespace nova {
class Renderer {
public:
 bool initialize(ANativeWindow* window); void resize(int width,int height);
 void render(float timeSeconds,float playerX,float playerZ,float jump,bool moving);
 void shutdown();
private:
 EGLDisplay display_{EGL_NO_DISPLAY}; EGLSurface surface_{EGL_NO_SURFACE}; EGLContext context_{EGL_NO_CONTEXT};
 int width_{0},height_{0}; bool ready_{false}; GLuint sceneProgram_{0},glassProgram_{0},vbo_{0}; GLint sceneMvp_{-1},sceneTint_{-1},glassRect_{-1},glassColor_{-1},glassTime_{-1};
 void drawBox(const float* mvp,const float* tint); void drawGlass(float x,float y,float w,float h,float radius,float r,float g,float b,float a,float time);
};
}
