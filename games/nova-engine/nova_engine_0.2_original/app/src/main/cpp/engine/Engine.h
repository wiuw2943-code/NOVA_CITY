#pragma once
#include <android_native_app_glue.h>
#include "Renderer.h"
#include "Scene.h"
namespace nova {
class Engine { public: void run(android_app* app); void handleCommand(android_app* app,int32_t command); int32_t handleInput(AInputEvent* event);
private: Renderer renderer_; Scene scene_; bool initialized_{false}; float playerX_{0},playerZ_{0},jump_{0}; bool left_{false},right_{false},forward_{false},back_{false}; float lastFrame_{0};
};
}
