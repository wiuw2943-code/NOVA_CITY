#include "Engine.h"
#include <android/log.h>
#include <time.h>
#include <cmath>
#include <algorithm>
#define NOVA_LOGI(...) __android_log_print(ANDROID_LOG_INFO,"NOVA_ENGINE",__VA_ARGS__)
namespace nova {
static float secondsNow(){timespec ts{};clock_gettime(CLOCK_MONOTONIC,&ts);return float(ts.tv_sec)+float(ts.tv_nsec)/1.0e9f;}
static void commandCallback(android_app* app,int32_t cmd){auto* e=static_cast<Engine*>(app->userData);if(e)e->handleCommand(app,cmd);}
static int32_t inputCallback(android_app* app,AInputEvent* event){auto* e=static_cast<Engine*>(app->userData);return e?e->handleInput(event):0;}
void Engine::handleCommand(android_app* app,int32_t cmd){switch(cmd){case APP_CMD_INIT_WINDOW:if(app->window&&!initialized_){initialized_=renderer_.initialize(app->window);NOVA_LOGI("NOVA renderer: %s",initialized_?"ready":"failed");}break;case APP_CMD_TERM_WINDOW:renderer_.shutdown();initialized_=false;break;case APP_CMD_WINDOW_RESIZED:if(initialized_&&app->window)renderer_.resize(ANativeWindow_getWidth(app->window),ANativeWindow_getHeight(app->window));break;default:break;}}
int32_t Engine::handleInput(AInputEvent* event){if(AInputEvent_getType(event)!=AINPUT_EVENT_TYPE_MOTION)return 0;int action=AMotionEvent_getAction(event)&AMOTION_EVENT_ACTION_MASK;float x=AMotionEvent_getX(event,0),y=AMotionEvent_getY(event,0);if(action==AMOTION_EVENT_ACTION_DOWN||action==AMOTION_EVENT_ACTION_MOVE){// Left third: virtual directional pad. Right side: tap/hold to jump.
 float width=app->window?float(ANativeWindow_getWidth(app->window)):840.0f;
 float height=app->window?float(ANativeWindow_getHeight(app->window)):400.0f;
 if(x<width*0.42f){left_=x<width*0.14f;right_=x>width*0.28f;forward_=y<height*0.5f;back_=y>=height*0.5f;}else{jump_=0.42f;}
 return 1;}if(action==AMOTION_EVENT_ACTION_UP||action==AMOTION_EVENT_ACTION_CANCEL){left_=right_=forward_=back_=false;return 1;}return 0;}
void Engine::run(android_app* app){app->userData=this;app->onAppCmd=commandCallback;app->onInputEvent=inputCallback;lastFrame_=secondsNow();while(!app->destroyRequested){android_poll_source* source=nullptr;int ident=ALooper_pollOnce(initialized_?0:-1,nullptr,nullptr,reinterpret_cast<void**>(&source));if(ident>=0&&source)source->process(app,source);float now=secondsNow(),dt=std::min(now-lastFrame_,0.05f);lastFrame_=now;if(initialized_){float dx=(right_?1.0f:0.0f)-(left_?1.0f:0.0f),dz=(back_?1.0f:0.0f)-(forward_?1.0f:0.0f);float len=std::sqrt(dx*dx+dz*dz);if(len>0){dx/=len;dz/=len;playerX_+=dx*2.2f*dt;playerZ_+=dz*2.2f*dt;}jump_=std::max(0.0f,jump_-dt*1.4f);renderer_.render(now,playerX_,playerZ_,jump_,len>0);}}renderer_.shutdown();}
}
