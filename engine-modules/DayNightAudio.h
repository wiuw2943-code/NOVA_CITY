#pragma once
// DayNightAudio (2026-12-13): standalone, pure-logic day/night + weather
// blend + audio-event maths. Header-only, no GL/Android/engine deps
// (only <cmath>/<algorithm>) -> host-testable (tools/test_daynight.cpp).
//
// Why standalone: the live paths scatter these rules -- Engine.cpp owns
// dayTime_ advance + weather timer, Renderer.cpp re-derives dayF/duskF/
// sky/sun/lamp factors inline (twice), WeatherRule.h switches weather
// instantly with no cloudy state or blend, and audio is a single
// soundEvent_ string slot in Engine + procedural SoundPool loops in
// Java with no priority/distance model. This header is the testable
// single source those call sites can adopt incrementally; it does not
// replace WeatherRule's typhoon state (see mapping note below).
//
// Conventions matched to the existing game so adoption is drop-in:
//   * hour in [0,24), default start 10:00, 1 game hour per 60 real
//     seconds (Engine::step: dayTime_ += dt/60) -- same rate as GTA3
//     (1 real second = 1 game minute, 24-minute day).
//   * sunrise ~06:00, sunset ~18:30, night test <6.5 or >18.5
//     (Engine headlights / Renderer lamp pools).
//   * rain road friction 0.62, fog 0.85 (WeatherRule::weatherGrip).
//   * clear visibility 900 m, rain 420 m, fog 260 m
//     (WeatherRule::weatherFogBase). Cloudy is new: 650 m.
// Weather mapping if wired beside WeatherRule: dna Clear=0, Rain=1,
// Fog=2 line up with WeatherRule ids; Cloudy=4 is new and Typhoon=3
// stays WeatherRule-only (treat as Rain with intensity >1 there).
#include <algorithm>
#include <cmath>

namespace nova {
namespace dna {

// ---------- small helpers ----------
inline float clampf(float v, float lo, float hi) {
    if (!(v >= lo)) return lo; // also catches NaN
    return v > hi ? hi : v;
}
inline float lerpf(float a, float b, float t) { return a + (b - a) * t; }
inline float smoothstep(float e0, float e1, float x) {
    if (e1 <= e0) return x >= e1 ? 1.0f : 0.0f;
    float t = clampf((x - e0) / (e1 - e0), 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}
struct Color { float r, g, b; };
inline Color lerpColor(Color a, Color b, float t) {
    return {lerpf(a.r, b.r, t), lerpf(a.g, b.g, t), lerpf(a.b, b.b, t)};
}

// ---------- day/night cycle ----------
// Wrap any hour value into [0,24). NaN/inf degrade to the 10:00 default.
inline float wrapHour(float h) {
    if (!std::isfinite(h)) return 10.0f;
    float w = std::fmod(h, 24.0f);
    return w < 0.0f ? w + 24.0f : w;
}
// Advance the clock. secPerGameHour=60 matches Engine + GTA3 pacing;
// pass a larger value for a slower day. Negative dt rewinds (wrapped).
inline float advanceHour(float hour, float dtSec, float secPerGameHour = 60.0f) {
    if (!std::isfinite(dtSec)) return wrapHour(hour);
    float rate = (std::isfinite(secPerGameHour) && secPerGameHour > 0.0f)
                     ? secPerGameHour : 60.0f;
    return wrapHour(hour + dtSec / rate);
}
// Whole hours/minutes for a HUD clock (MainActivity hudClock format).
inline void clockHM(float hour, int& hh, int& mm) {
    float h = wrapHour(hour);
    hh = (int)h;
    mm = (int)((h - (float)hh) * 60.0f);
    if (mm > 59) mm = 59;
}
// Existing binary night test (headlights, lamp pools, night mobs).
inline bool isNight(float hour) {
    float h = wrapHour(hour);
    return h < 6.5f || h > 18.5f;
}

struct SunState {
    float elevationDeg; // -90..90, negative below horizon
    float azimuthDeg;   // 0=east at sunrise -> 90=south noon -> 180=west
    float dirX, dirY, dirZ; // unit vector TOWARD the sun (y up)
    float dayFactor;    // 0 night .. 1 noon (Renderer dayF equivalent)
    float duskFactor;   // 0..1 dawn/dusk warmth envelope
    float nightFactor;  // 0 day .. 1 deep night (emissive windows)
};
inline SunState sunAt(float hour) {
    float h = wrapHour(hour);
    // Solar arc over the 06:00..18:30 daylight window (12.5 h), so the
    // sun is at the horizon at both ends instead of Renderer.cpp's
    // 06:00..18:00 sine which is already dark at the 18.5 night test.
    const float kSunrise = 6.0f, kSunset = 18.5f;
    float arc = (h - kSunrise) / (kSunset - kSunrise); // 0..1 in daylight
    float ang = arc * 3.14159265f;                     // 0..pi
    float elev = std::sin(ang);                        // -..1..-
    SunState s;
    s.elevationDeg = std::asin(clampf(elev, -1.0f, 1.0f)) * 57.2957795f;
    s.azimuthDeg = arc * 180.0f;
    // East (+x) at dawn, overhead-ish south tilt at noon, west at dusk.
    // z tilt 0.35 matches Renderer gSunDir[2] so shadows don't jump.
    float cx = std::cos(ang) * 0.85f, cy = elev, cz = 0.35f;
    float len = std::sqrt(cx * cx + cy * cy + cz * cz);
    if (len < 1e-6f) len = 1.0f;
    s.dirX = cx / len; s.dirY = cy / len; s.dirZ = cz / len;
    s.dayFactor = clampf(elev, 0.0f, 1.0f);
    float dawn = clampf(1.0f - std::abs(h - 6.4f) / 1.1f, 0.0f, 1.0f);
    float dusk = clampf(1.0f - std::abs(h - 18.3f) / 1.3f, 0.0f, 1.0f);
    s.duskFactor = std::max(dawn, dusk);
    s.nightFactor = clampf(1.0f - s.dayFactor * 1.5f, 0.0f, 1.0f);
    return s;
}

struct SkyState {
    Color zenith;    // sky top (Renderer uTop)
    Color horizon;   // sky bottom / fog colour (Renderer uBot, gFog)
    Color sunColor;  // directional light colour, pre-intensity
    float sunIntensity;   // 0.42 moonlight floor .. ~1.17 noon
    float ambient;        // hemisphere ambient scale 0..1
    float lampFactor;     // 0 lamps off .. 1 fully on (smooth)
    bool lampsOn;         // threshold form of lampFactor
};
// Keyframe interpolation over the day. Anchors preserve the shipped
// look: azure noon (0.58,0.73,0.90 horizon), dark-blue night, only a
// whisper of warm at dawn/dusk (user: no purple sky, 0.9.7).
inline SkyState skyAt(float hour) {
    struct Key { float h; Color zen, hor, sun; float sunI, amb; };
    static const Key kKeys[] = {
        {0.0f,  {0.02f,0.04f,0.10f}, {0.03f,0.05f,0.12f}, {0.55f,0.65f,0.95f}, 0.42f, 0.25f},
        {5.0f,  {0.02f,0.04f,0.10f}, {0.04f,0.06f,0.13f}, {0.55f,0.65f,0.95f}, 0.42f, 0.25f},
        {6.4f,  {0.10f,0.22f,0.45f}, {0.55f,0.42f,0.34f}, {1.05f,0.62f,0.45f}, 0.62f, 0.45f},
        {8.0f,  {0.12f,0.38f,0.72f}, {0.50f,0.66f,0.86f}, {1.00f,0.95f,0.88f}, 1.00f, 0.85f},
        {12.0f, {0.12f,0.38f,0.72f}, {0.58f,0.73f,0.90f}, {1.00f,1.00f,1.00f}, 1.17f, 1.00f},
        {16.5f, {0.12f,0.36f,0.70f}, {0.56f,0.70f,0.88f}, {1.00f,0.96f,0.86f}, 1.05f, 0.92f},
        {18.3f, {0.08f,0.18f,0.42f}, {0.62f,0.40f,0.28f}, {1.05f,0.60f,0.38f}, 0.66f, 0.50f},
        {19.5f, {0.03f,0.06f,0.16f}, {0.10f,0.10f,0.20f}, {0.60f,0.68f,0.95f}, 0.45f, 0.30f},
        {24.0f, {0.02f,0.04f,0.10f}, {0.03f,0.05f,0.12f}, {0.55f,0.65f,0.95f}, 0.42f, 0.25f},
    };
    float h = wrapHour(hour);
    const Key* a = &kKeys[0];
    const Key* b = &kKeys[sizeof(kKeys) / sizeof(kKeys[0]) - 1];
    for (size_t i = 0; i + 1 < sizeof(kKeys) / sizeof(kKeys[0]); i++) {
        if (h >= kKeys[i].h && h <= kKeys[i + 1].h) { a = &kKeys[i]; b = &kKeys[i + 1]; break; }
    }
    float span = b->h - a->h;
    float t = span > 0.0f ? smoothstep(a->h, b->h, h) : 0.0f;
    SkyState s;
    s.zenith = lerpColor(a->zen, b->zen, t);
    s.horizon = lerpColor(a->hor, b->hor, t);
    s.sunColor = lerpColor(a->sun, b->sun, t);
    s.sunIntensity = lerpf(a->sunI, b->sunI, t);
    s.ambient = lerpf(a->amb, b->amb, t);
    // Street lamps: fade in over the last hour of daylight (dayFactor
    // 0.18 -> 0.02, full by the 18.5 headlight threshold), out at dawn.
    SunState sun = sunAt(h);
    s.lampFactor = 1.0f - smoothstep(0.02f, 0.18f, sun.dayFactor);
    s.lampsOn = s.lampFactor >= 0.5f;
    return s;
}
// Stateful lamp switch with hysteresis, so lamps near the threshold
// (or a player idling at dusk) don't flicker on/off every frame --
// the current binary night test has no such guard.
struct LampSwitch {
    bool on = false;
    // Returns true only on the frame the state flips.
    bool update(float hour) {
        float f = skyAt(hour).lampFactor;
        bool want = on ? (f > 0.35f) : (f >= 0.55f);
        bool flipped = want != on;
        on = want;
        return flipped;
    }
};

// ---------- weather state machine (clear/cloudy/rain/fog) ----------
enum Weather : int { WX_CLEAR = 0, WX_RAIN = 1, WX_FOG = 2, WX_CLOUDY = 4 };
inline bool weatherValid(int w) {
    return w == WX_CLEAR || w == WX_RAIN || w == WX_FOG || w == WX_CLOUDY;
}
// Transition table. Cloudy is the buffer state GTA-style: clear skies
// cloud over before rain, rain breaks up through cloudy, fog burns
// off through cloudy. Direct clear<->rain jumps are rare, never the
// norm (WeatherRule jumps instantly between all of its states).
inline int weatherNextState(int cur, float roll01) {
    float r = clampf(roll01, 0.0f, 0.9999f);
    switch (cur) {
        case WX_CLOUDY:
            if (r < 0.40f) return WX_CLOUDY;
            if (r < 0.65f) return WX_CLEAR;
            if (r < 0.92f) return WX_RAIN;
            return WX_FOG;
        case WX_RAIN:
            if (r < 0.45f) return WX_RAIN;
            if (r < 0.80f) return WX_CLOUDY;
            if (r < 0.92f) return WX_FOG;
            return WX_CLEAR;
        case WX_FOG:
            if (r < 0.50f) return WX_FOG;
            if (r < 0.85f) return WX_CLOUDY;
            if (r < 0.97f) return WX_RAIN;
            return WX_CLEAR;
        default: // clear, and invalid states recover clear-biased
            if (r < 0.55f) return WX_CLEAR;
            if (r < 0.90f) return WX_CLOUDY;
            if (r < 0.97f) return WX_FOG;
            return WX_RAIN;
    }
}
struct WeatherParams {
    float visibilityM;   // fog distance fed to Renderer uFogDist
    float friction;      // tyre grip multiplier (Vehicle clamp 0.35..1)
    float rainIntensity; // streak density, 0 = dry
    float cloudCover;    // 0..1 sky cloud amount
    float sunMul;        // directional light multiplier
    float windMS;        // rain slant / gust base
    float wetness;       // 0 dry .. 1 soaked (puddles, lamp pools)
};
inline WeatherParams weatherParams(int w) {
    switch (w) {
        case WX_RAIN:   return {420.0f, 0.62f, 1.0f, 0.9f, 0.70f, 2.2f, 1.0f};
        case WX_FOG:    return {260.0f, 0.85f, 0.0f, 0.7f, 0.85f, 0.5f, 0.4f};
        case WX_CLOUDY: return {650.0f, 0.95f, 0.0f, 0.65f, 0.88f, 1.0f, 0.1f};
        default:        return {900.0f, 1.00f, 0.0f, 0.15f, 1.00f, 0.0f, 0.0f};
    }
}
inline WeatherParams lerpParams(const WeatherParams& a, const WeatherParams& b, float t) {
    t = clampf(t, 0.0f, 1.0f);
    WeatherParams p;
    p.visibilityM = lerpf(a.visibilityM, b.visibilityM, t);
    p.friction = lerpf(a.friction, b.friction, t);
    p.rainIntensity = lerpf(a.rainIntensity, b.rainIntensity, t);
    p.cloudCover = lerpf(a.cloudCover, b.cloudCover, t);
    p.sunMul = lerpf(a.sunMul, b.sunMul, t);
    p.windMS = lerpf(a.windMS, b.windMS, t);
    p.wetness = lerpf(a.wetness, b.wetness, t);
    return p;
}
// Smooth transition between weather states over `durationSec` real
// seconds (GTA3 cross-fades weather; the live game snaps fog/rain/
// grip in one frame when weatherT_ expires). Wetness dries slower
// than it soaks: leaving rain keeps wet roads briefly via the
// asymmetric rate in update().
struct WeatherBlend {
    int from = WX_CLEAR;
    int to = WX_CLEAR;
    float t = 1.0f;           // 0..1 through the transition
    float durationSec = 20.0f;
    float wetness = 0.0f;     // lagged road wetness state
    void setImmediate(int w) {
        from = to = weatherValid(w) ? w : WX_CLEAR;
        t = 1.0f;
        wetness = weatherParams(to).wetness;
    }
    void transitionTo(int w, float durSec = 20.0f) {
        int target = weatherValid(w) ? w : WX_CLEAR;
        if (target == to && t >= 1.0f) return;
        // Re-targeting mid-blend: bake current params as the new start
        // by collapsing to the nearer endpoint state for the table,
        // keeping t so nothing pops.
        from = (t < 0.5f) ? from : to;
        to = target;
        if (from == to) { t = 1.0f; return; }
        t = 0.0f;
        durationSec = (std::isfinite(durSec) && durSec > 0.0f) ? durSec : 20.0f;
    }
    bool transitioning() const { return t < 1.0f; }
    int current() const { return t < 0.5f ? from : to; }
    void update(float dtSec) {
        if (!std::isfinite(dtSec) || dtSec <= 0.0f) return;
        if (t < 1.0f) t = clampf(t + dtSec / durationSec, 0.0f, 1.0f);
        float targetWet = params().wetness;
        // Soak fast (~15 s), dry slow (~90 s).
        float rate = targetWet > wetness ? dtSec / 15.0f : dtSec / 90.0f;
        wetness += clampf(targetWet - wetness, -rate, rate);
        wetness = clampf(wetness, 0.0f, 1.0f);
    }
    WeatherParams params() const {
        float e = t * t * (3.0f - 2.0f * t); // smoothstep easing
        return lerpParams(weatherParams(from), weatherParams(to), e);
    }
    // Grip actually felt: blend friction, further reduced while the
    // road is still wet after rain stops. Never below the 0.35 floor
    // Vehicle::drive already clamps to.
    float effectiveFriction() const {
        float base = params().friction;
        float wetPenalty = 1.0f - 0.25f * wetness;
        return clampf(std::min(base, wetPenalty), 0.35f, 1.0f);
    }
};

// ---------- audio event priority + distance attenuation ----------
// Priority bands (higher wins). The live path has ONE soundEvent_
// string per stateJson poll, so simultaneous events overwrite each
// other in call order (a gull cry can eat a gunshot); Java plays
// everything at priority 1 in a 10-stream SoundPool. These bands are
// what a queue/steal policy needs, and map onto SoundPool priorities.
enum AudioKind : int {
    AU_AMBIENT = 0,   // city/sea/rain loops
    AU_FOLEY = 1,     // footsteps, splash, door, land
    AU_VEHICLE = 2,   // engine/road/wind loops, horn, joint thump
    AU_WORLD = 3,     // gull, thunder, distant crash
    AU_COMBAT = 4,    // shot, swing, hit, crash (near)
    AU_CRITICAL = 5,  // busted, mission sting, ending
};
inline int audioPriority(int kind) {
    return (kind >= AU_AMBIENT && kind <= AU_CRITICAL) ? kind : AU_FOLEY;
}
// Ducking: while a higher band is active, lower bands are scaled
// down instead of competing (GTA-style: dialogue/mission over radio
// and ambience). Same/higher band is never ducked.
inline float duckGain(int kind, int highestActiveKind) {
    int k = audioPriority(kind), h = audioPriority(highestActiveKind);
    if (h <= k) return 1.0f;
    int gap = h - k;
    if (gap == 1) return 0.7f;
    if (gap == 2) return 0.45f;
    return 0.25f;
}
// Voice stealing when the pool is full: a new event may evict the
// quietest victim only if it outranks it, or ties it while the
// victim is already nearly inaudible. Critical events always play.
inline bool audioCanSteal(int newKind, int victimKind, float victimGain) {
    int n = audioPriority(newKind), v = audioPriority(victimKind);
    if (n == AU_CRITICAL) return true;
    if (n > v) return true;
    return n == v && clampf(victimGain, 0.0f, 1.0f) < 0.08f;
}
// Distance attenuation. Inverse-square-ish (OpenAL inverse clamped)
// inside maxDist, hard silence beyond it so far events cost no voice.
inline float distanceGain(float distM, float refDistM = 4.0f, float maxDistM = 120.0f) {
    if (!std::isfinite(distM)) return 0.0f;
    float ref = (std::isfinite(refDistM) && refDistM > 0.0f) ? refDistM : 4.0f;
    float maxD = (std::isfinite(maxDistM) && maxDistM > ref) ? maxDistM : ref + 1.0f;
    float d = std::max(distM, 0.0f);
    if (d >= maxD) return 0.0f;
    float g = ref / std::max(d, ref);
    // Fade the last 15% to zero so voices don't pop at the cutoff.
    g *= 1.0f - smoothstep(maxD * 0.85f, maxD, d);
    return clampf(g, 0.0f, 1.0f);
}
// Stereo pan -1 (left) .. +1 (right) for a source offset from the
// listener. yaw uses the NOVA convention forward=(sin yaw, cos yaw),
// right=(-cos yaw, sin yaw) -- same basis as Engine movement/camera.
inline float stereoPan(float dx, float dz, float listenerYaw) {
    float dist = std::sqrt(dx * dx + dz * dz);
    if (!(dist > 1e-4f) || !std::isfinite(listenerYaw)) return 0.0f;
    float rx = -std::cos(listenerYaw), rz = std::sin(listenerYaw);
    float side = (dx * rx + dz * rz) / dist; // -1..1
    // Soften: full-hard pan only for sources abeam and close.
    float closeness = clampf(1.0f - dist / 60.0f, 0.35f, 1.0f);
    return clampf(side * closeness, -1.0f, 1.0f);
}
// Occlusion (source behind a building/wall): gain + lowpass cutoff.
// Java SoundPool cannot filter, but the gain term applies today and
// the cutoff is ready for an AudioTrack/OpenSL path.
inline float occlusionGain(float occluded01) {
    return lerpf(1.0f, 0.35f, clampf(occluded01, 0.0f, 1.0f));
}
inline float occlusionCutoffHz(float distM, float occluded01) {
    float d = std::isfinite(distM) ? std::max(distM, 0.0f) : 0.0f;
    float air = lerpf(16000.0f, 2500.0f, clampf(d / 120.0f, 0.0f, 1.0f));
    return lerpf(air, 700.0f, clampf(occluded01, 0.0f, 1.0f));
}
struct AudioMix { float gain; float pan; float cutoffHz; bool audible; };
// One-call mix for a positional event: base volume x distance x
// occlusion x ducking, with pan. `audible=false` means skip the
// voice entirely (too far / ducked to silence).
inline AudioMix mixPositional(int kind, int highestActiveKind,
                              float baseVol, float dx, float dz,
                              float listenerYaw, float occluded01 = 0.0f,
                              float refDistM = 4.0f, float maxDistM = 120.0f) {
    float dist = std::sqrt(dx * dx + dz * dz);
    float g = clampf(baseVol, 0.0f, 1.0f) * distanceGain(dist, refDistM, maxDistM) *
              occlusionGain(occluded01) * duckGain(kind, highestActiveKind);
    AudioMix m;
    m.gain = clampf(g, 0.0f, 1.0f);
    m.pan = stereoPan(dx, dz, listenerYaw);
    m.cutoffHz = occlusionCutoffHz(dist, occluded01);
    m.audible = m.gain >= 0.01f;
    return m;
}

} // namespace dna
} // namespace nova
