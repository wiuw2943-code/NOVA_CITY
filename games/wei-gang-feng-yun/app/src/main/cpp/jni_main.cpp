#include <jni.h>
#include <string>
#include "engine/Engine.h"
static nova::Engine g_engine;
static std::string j2s(JNIEnv* env, jstring s){
    if(!s) return "";
    const char* c=env->GetStringUTFChars(s,nullptr);
    std::string r=c?c:"";
    if(c) env->ReleaseStringUTFChars(s,c);
    return r;
}
// 0.9.9.1 hardening: a C++ exception escaping a JNI function calls
// std::terminate and aborts the whole app (flash-quit). Every entry point
// below is wrapped so native failures degrade to "no-op / false / empty"
// instead of killing the process. Java callers already tolerate those.
#define CGTE_TRY try {
#define CGTE_CATCH_VOID } catch (...) {}
#define CGTE_CATCH_RET(ret) } catch (...) { return ret; }
extern "C" {
JNIEXPORT jboolean JNICALL Java_com_nova_engine_NativeBridge_nativeInit(JNIEnv*, jobject, jint w, jint h){
    CGTE_TRY return g_engine.initGL(w,h) ? JNI_TRUE : JNI_FALSE; CGTE_CATCH_RET(JNI_FALSE)
}
JNIEXPORT void JNICALL Java_com_nova_engine_NativeBridge_nativeResize(JNIEnv*, jobject, jint w, jint h){
    CGTE_TRY g_engine.resize(w,h); CGTE_CATCH_VOID
}
JNIEXPORT void JNICALL Java_com_nova_engine_NativeBridge_nativeFrame(JNIEnv*, jobject, jfloat dt){
    CGTE_TRY g_engine.frame(dt); CGTE_CATCH_VOID
}
JNIEXPORT void JNICALL Java_com_nova_engine_NativeBridge_nativeShutdown(JNIEnv*, jobject){
    CGTE_TRY g_engine.shutdown(); CGTE_CATCH_VOID
}
JNIEXPORT void JNICALL Java_com_nova_engine_NativeBridge_nativeSetJoy(JNIEnv*, jobject, jfloat x, jfloat y){
    CGTE_TRY g_engine.setJoy(x,y); CGTE_CATCH_VOID
}
JNIEXPORT void JNICALL Java_com_nova_engine_NativeBridge_nativeLook(JNIEnv*, jobject, jfloat dx, jfloat dy){
    CGTE_TRY g_engine.look(dx,dy); CGTE_CATCH_VOID
}
JNIEXPORT void JNICALL Java_com_nova_engine_NativeBridge_nativeSetBtn(JNIEnv* env, jobject, jstring id, jboolean down){
    CGTE_TRY g_engine.setBtn(j2s(env,id).c_str(), down==JNI_TRUE); CGTE_CATCH_VOID
}
JNIEXPORT void JNICALL Java_com_nova_engine_NativeBridge_nativeAction(JNIEnv* env, jobject, jstring id){
    CGTE_TRY g_engine.action(j2s(env,id).c_str()); CGTE_CATCH_VOID
}
JNIEXPORT void JNICALL Java_com_nova_engine_NativeBridge_nativeSetSettings(JNIEnv* env, jobject, jfloat sens, jboolean invertY, jboolean invertMove, jstring quality, jboolean glassBlur, jboolean firstPerson){
    CGTE_TRY g_engine.setSettings(sens, invertY==JNI_TRUE, invertMove==JNI_TRUE, j2s(env,quality).c_str(), glassBlur==JNI_TRUE, firstPerson==JNI_TRUE); CGTE_CATCH_VOID
}
JNIEXPORT void JNICALL Java_com_nova_engine_NativeBridge_nativeSetSettingsEx(JNIEnv* env, jobject, jfloat sens, jfloat sensAds, jfloat gyroSens, jfloat gyroSensAds, jfloat joySens, jfloat joyDeadzone, jint gyroMode, jboolean gyroSteer, jboolean gyroInvert, jboolean invertY, jboolean invertMove, jstring quality, jboolean glassBlur, jboolean firstPerson){
    CGTE_TRY g_engine.setSettingsEx(sens, sensAds, gyroSens, gyroSensAds, joySens, joyDeadzone, (int)gyroMode,
        gyroSteer==JNI_TRUE, gyroInvert==JNI_TRUE, invertY==JNI_TRUE, invertMove==JNI_TRUE,
        j2s(env,quality).c_str(), glassBlur==JNI_TRUE, firstPerson==JNI_TRUE); CGTE_CATCH_VOID
}
JNIEXPORT void JNICALL Java_com_nova_engine_NativeBridge_nativeGyro(JNIEnv*, jobject, jfloat wx, jfloat wy, jfloat wz, jfloat dt){
    CGTE_TRY g_engine.gyro(wx, wy, wz, dt); CGTE_CATCH_VOID
}
JNIEXPORT void JNICALL Java_com_nova_engine_NativeBridge_nativeApplySave(JNIEnv* env, jobject, jstring json){
    CGTE_TRY g_engine.applySaveJson(j2s(env,json)); CGTE_CATCH_VOID
}
JNIEXPORT jstring JNICALL Java_com_nova_engine_NativeBridge_nativeStateJson(JNIEnv* env, jobject){
    CGTE_TRY return env->NewStringUTF(g_engine.stateJson().c_str()); CGTE_CATCH_RET(env->NewStringUTF("{}"))
}
JNIEXPORT jstring JNICALL Java_com_nova_engine_NativeBridge_nativeExportJson(JNIEnv* env, jobject){
    CGTE_TRY return env->NewStringUTF(g_engine.exportGameplayJson().c_str()); CGTE_CATCH_RET(env->NewStringUTF("{}"))
}
JNIEXPORT void JNICALL Java_com_nova_engine_NativeBridge_nativeStartMission(JNIEnv* env, jobject, jstring id){
    CGTE_TRY g_engine.startMission(j2s(env,id)); CGTE_CATCH_VOID
}
JNIEXPORT void JNICALL Java_com_nova_engine_NativeBridge_nativeSetSafeMode(JNIEnv*, jobject, jboolean on){
    CGTE_TRY g_engine.setSafeMode(on==JNI_TRUE); CGTE_CATCH_VOID
}
JNIEXPORT void JNICALL Java_com_nova_engine_NativeBridge_nativeSetAdmin(JNIEnv*, jobject, jfloat walk, jfloat sprint, jfloat scale, jboolean fly, jfloat flySpeed, jfloat jump, jfloat grav, jboolean god, jboolean infAmmo){
    CGTE_TRY g_engine.setAdmin(walk,sprint,scale,fly==JNI_TRUE,flySpeed,jump,grav,god==JNI_TRUE,infAmmo==JNI_TRUE); CGTE_CATCH_VOID
}
JNIEXPORT void JNICALL Java_com_nova_engine_NativeBridge_nativeSetTouchLook(JNIEnv*, jobject, jboolean on){
    CGTE_TRY g_engine.setTouchLookActive(on==JNI_TRUE); CGTE_CATCH_VOID
}
JNIEXPORT void JNICALL Java_com_nova_engine_NativeBridge_nativeSetNpcsEnabled(JNIEnv*, jobject, jboolean on){
    CGTE_TRY g_engine.setNpcsEnabled(on==JNI_TRUE); CGTE_CATCH_VOID
}
JNIEXPORT void JNICALL Java_com_nova_engine_NativeBridge_nativeDiscard(JNIEnv* env, jobject, jstring item){
    CGTE_TRY g_engine.discard(j2s(env,item)); CGTE_CATCH_VOID
}
JNIEXPORT void JNICALL Java_com_nova_engine_NativeBridge_nativeSetWaypoint(JNIEnv*, jobject, jfloat x, jfloat z, jboolean on){
    CGTE_TRY g_engine.setWaypoint(x,z,on==JNI_TRUE); CGTE_CATCH_VOID
}
JNIEXPORT void JNICALL Java_com_nova_engine_NativeBridge_nativeSetPhoneOut(JNIEnv*, jobject, jboolean on){
    CGTE_TRY g_engine.setPhoneOut(on==JNI_TRUE); CGTE_CATCH_VOID
}
JNIEXPORT void JNICALL Java_com_nova_engine_NativeBridge_nativeSetDemoMode(JNIEnv*, jobject, jint mode, jboolean chunkDebug){
    CGTE_TRY g_engine.setDemoMode((int)mode, chunkDebug==JNI_TRUE); CGTE_CATCH_VOID
}
// 0.9.9 glTF: asset bytes from Java (AssetManager). auxNames/auxData carry
// external .bin/.png files referenced by .gltf documents.
static std::vector<uint8_t> jbytes(JNIEnv* env, jbyteArray arr){
    std::vector<uint8_t> out;
    if(!arr) return out;
    jsize n=env->GetArrayLength(arr);
    if(n<=0) return out;
    out.resize((size_t)n);
    env->GetByteArrayRegion(arr,0,n,reinterpret_cast<jbyte*>(out.data()));
    return out;
}
JNIEXPORT jboolean JNICALL Java_com_nova_engine_NativeBridge_nativeLoadGltf(JNIEnv* env, jobject, jstring name, jbyteArray main, jobjectArray auxNames, jobjectArray auxData){
    CGTE_TRY
    std::unordered_map<std::string,std::vector<uint8_t>> aux;
    if(auxNames&&auxData){
        jsize n=env->GetArrayLength(auxNames);
        jsize nd=env->GetArrayLength(auxData);
        if(n>nd) n=nd; // 0.9.9.1: never read past the shorter array
        for(jsize i=0;i<n;i++){
            auto nm=(jstring)env->GetObjectArrayElement(auxNames,i);
            auto dt=(jbyteArray)env->GetObjectArrayElement(auxData,i);
            aux[j2s(env,nm)]=jbytes(env,dt);
            if(nm) env->DeleteLocalRef(nm);
            if(dt) env->DeleteLocalRef(dt);
        }
    }
    return g_engine.loadGltfModel(j2s(env,name), jbytes(env,main), aux) ? JNI_TRUE : JNI_FALSE;
    CGTE_CATCH_RET(JNI_FALSE)
}
JNIEXPORT void JNICALL Java_com_nova_engine_NativeBridge_nativeSetWorldMode(JNIEnv*, jobject, jint mode){
    CGTE_TRY g_engine.setWorldMode((int)mode); CGTE_CATCH_VOID
}
JNIEXPORT void JNICALL Java_com_nova_engine_NativeBridge_nativeSetGameMode(JNIEnv*, jobject, jint mode){
    CGTE_TRY g_engine.setGameMode((int)mode); CGTE_CATCH_VOID
}
JNIEXPORT jboolean JNICALL Java_com_nova_engine_NativeBridge_nativeNetHost(JNIEnv* env, jobject, jstring name){
    CGTE_TRY return g_engine.netHost(j2s(env,name)) ? JNI_TRUE : JNI_FALSE; CGTE_CATCH_RET(JNI_FALSE)
}
JNIEXPORT jboolean JNICALL Java_com_nova_engine_NativeBridge_nativeNetJoin(JNIEnv* env, jobject, jstring ip, jstring name){
    CGTE_TRY return g_engine.netJoin(j2s(env,ip), j2s(env,name)) ? JNI_TRUE : JNI_FALSE; CGTE_CATCH_RET(JNI_FALSE)
}
JNIEXPORT void JNICALL Java_com_nova_engine_NativeBridge_nativeNetLeave(JNIEnv*, jobject){
    CGTE_TRY g_engine.netLeave(); CGTE_CATCH_VOID
}
JNIEXPORT jstring JNICALL Java_com_nova_engine_NativeBridge_nativeNetStatus(JNIEnv* env, jobject){
    CGTE_TRY return env->NewStringUTF(g_engine.netStatus().c_str()); CGTE_CATCH_RET(env->NewStringUTF(""))
}
JNIEXPORT jstring JNICALL Java_com_nova_engine_NativeBridge_nativeNetDiscover(JNIEnv* env, jobject){
    CGTE_TRY return env->NewStringUTF(g_engine.netDiscover().c_str()); CGTE_CATCH_RET(env->NewStringUTF(""))
}
JNIEXPORT jstring JNICALL Java_com_nova_engine_NativeBridge_nativeNetLocalIp(JNIEnv* env, jobject){
    CGTE_TRY return env->NewStringUTF(g_engine.netLocalIp().c_str()); CGTE_CATCH_RET(env->NewStringUTF(""))
}
JNIEXPORT void JNICALL Java_com_nova_engine_NativeBridge_nativeSetGltfEnabled(JNIEnv*, jobject, jboolean on){
    CGTE_TRY g_engine.setGltfEnabled(on==JNI_TRUE); CGTE_CATCH_VOID
}
} // extern C
