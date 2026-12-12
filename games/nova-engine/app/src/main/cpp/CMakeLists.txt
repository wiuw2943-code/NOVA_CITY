cmake_minimum_required(VERSION 3.22.1)
project(nova_engine LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Merged build: Java Activity + GLSurfaceView owns EGL; C++ engine via JNI.
# native_main.cpp (NativeActivity entry) is kept in tree for reference but NOT built.
add_library(nova_engine SHARED
    jni_main.cpp
    engine/Engine.cpp
    engine/Renderer.cpp
    engine/Scene.cpp
    engine/Skeleton.cpp
    engine/World.cpp
    engine/NetInterface.cpp
    engine/Terrain.cpp
    engine/Voxel.cpp
    engine/GltfLoader.cpp
    engine/LanNet.cpp
)
target_include_directories(nova_engine PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}" "${CMAKE_CURRENT_SOURCE_DIR}/third_party")
target_compile_options(nova_engine PRIVATE -Wall -Wextra -O2)
target_link_libraries(nova_engine
    android
    log
    GLESv3
)
