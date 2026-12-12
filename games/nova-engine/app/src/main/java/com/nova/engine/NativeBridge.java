package com.nova.engine;

/** JNI bridge to the NOVA C++ engine (libnova_engine.so, OpenGL ES 3.0).
 *  Java owns EGL via GLSurfaceView + all text UI; C++ owns 3D rendering + gameplay. */
public class NativeBridge {
    static { System.loadLibrary("nova_engine"); }
    public static native boolean nativeInit(int w, int h);
    public static native void nativeResize(int w, int h);
    public static native void nativeFrame(float dt);
    public static native void nativeShutdown();
    public static native void nativeSetJoy(float x, float y);
    public static native void nativeLook(float dx, float dy);
    public static native void nativeSetBtn(String id, boolean down);
    public static native void nativeAction(String id);
    public static native void nativeSetSettings(float sens, boolean invertY, boolean invertMove, String quality, boolean glassBlur, boolean firstPerson);
    // 0.6: extended settings (sensitivities + gyro) and per-frame gyro input
    public static native void nativeSetSettingsEx(float sens, float sensAds, float gyroSens, float gyroSensAds,
        float joySens, float joyDeadzone, int gyroMode, boolean gyroSteer, boolean gyroInvert,
        boolean invertY, boolean invertMove, String quality, boolean glassBlur, boolean firstPerson);
    /** Angular velocity rad/s in device coords (x right, y up-portrait, z out of screen), dt seconds. */
    public static native void nativeGyro(float wx, float wy, float wz, float dt);
    public static native void nativeApplySave(String json);
    public static native String nativeStateJson();
    public static native String nativeExportJson();
    public static native void nativeStartMission(String id);
}
