package com.nova.engine;

/** JNI bridge to the NOVA C++ engine (libnova_engine.so, OpenGL ES 3.0).
 *  Java owns EGL via GLSurfaceView + all text UI; C++ owns 3D rendering + gameplay. */
public class NativeBridge {
    /** 0.9.1: guard the native load. 0.9.0 shipped without libc++_shared.so, so the
     *  static initializer threw UnsatisfiedLinkError on every launch (「屢次停止執行」).
     *  The packaging is fixed, but if the library ever fails to load again the app now
     *  shows a message instead of crash-looping; MainActivity checks LOADED before
     *  every native call site on the startup path. */
    public static final boolean LOADED;
    static {
        boolean ok=false;
        try{ System.loadLibrary("nova_engine"); ok=true; }
        catch(Throwable t){ android.util.Log.e("NOVA_ENGINE","loadLibrary failed",t); }
        LOADED=ok;
    }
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
    // 0.9.1: crash-loop safe mode (256 textures, no MSAA, smooth tier) + NPC toggle (default OFF)
    public static native void nativeSetSafeMode(boolean on);
    public static native void nativeSetNpcsEnabled(boolean on);
    // 0.9.8 P0: while a touch-look drag is active, gyro aiming pauses so the
    // two never fight (root cause of walk-forward auto pitch-up on device).
    public static native void nativeSetTouchLook(boolean on);
    // 0.9.8 admin ("最高者权限"): live tuning values from the floating window
    public static native void nativeSetAdmin(float walkMul, float sprintMul, float scale, boolean fly, float flySpeed, float jumpMul, float gravMul, boolean god, boolean infAmmo);
    // 0.9.3: discard toss, big-map waypoint, phone viewmodel
    public static native void nativeDiscard(String itemJson);
    public static native void nativeSetWaypoint(float x, float z, boolean on);
    public static native void nativeSetPhoneOut(boolean on);
    // 0.9.6 CGTE engine demos: 0=HK game, 1=procedural terrain, 2=voxel blocks
    public static native void nativeSetDemoMode(int mode, boolean chunkDebug);
}
