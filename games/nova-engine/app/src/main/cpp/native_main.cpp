#include <android_native_app_glue.h>
#include "engine/Engine.h"

void android_main(android_app* app) {
    app_dummy();
    nova::Engine engine;
    engine.run(app);
}
