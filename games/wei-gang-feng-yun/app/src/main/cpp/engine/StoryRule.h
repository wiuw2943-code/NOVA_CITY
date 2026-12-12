#pragma once
#include <cstring>
// Story round (2026-12-05): 《维港风云》 main-line rules, pure logic.
// Timeline (user 2026-12-05 11:37): story starts 1989 (mainland strike-hard,
// protagonist smuggled ashore), chapters advance the year, finale lands
// around the 1997 handover, all endings epilogue in 1999 (two years after
// the handover): deported / imprisoned (released years later) / permanent
// residency living in Hong Kong. Hidden ending D (shot by police) only
// triggers during the secret drug-run mission if caught even once.
// Pure logic, header-only, host-testable (tools/test_story.cpp).
namespace nova {

// Play mode (separate home entries; coexists with experiment/mod gating).
enum PlayMode : int { PLAY_FREE = 0, PLAY_MISSION = 1 };

// Ending ids: 0 none yet, 1 A deported, 2 B imprisoned, 3 C residency,
// 4 D hidden (shot dead by police during the drug run).
enum EndingId : int { END_NONE = 0, END_DEPORT = 1, END_PRISON = 2, END_RESIDENCY = 3, END_SHOT = 4 };

// Chapter index 0=prologue .. 5=finale. Year each chapter is set in.
inline int chapterYear(int chapter) {
    static const int kYears[6] = {1989, 1990, 1992, 1994, 1996, 1997};
    if (chapter < 0) chapter = 0;
    if (chapter > 5) chapter = 5;
    return kYears[chapter];
}
inline int epilogueYear() { return 1999; } // all endings look back from 1999

struct StoryState {
    int playMode = PLAY_FREE;
    int chapter = 0;          // 0 prologue .. 5 finale
    int exposure = 0;         // 暴露: how visible the illegal immigrant is
    int crime = 0;            // 罪行: seriousness of offences committed
    int renmai = 0;           // 人脉: people helped / guarantors
    int ending = END_NONE;
    bool hasLicense = false;  // 证件: unlocks the Central (legal) gun shop
    int gunShopChoice = 0;    // 0 none, 1 Mong Kok black market, 2 Central legal
    int forks = 0;            // bitmask of resolved fork groups (see kFork*)
    bool drugActive = false;  // secret drug run in progress
    bool drugDone = false;    // drug run completed without being caught
    bool drugCaught = false;  // caught during drug run -> ending D
};
inline int storyYear(const StoryState& s) {
    return s.ending != END_NONE ? epilogueYear() : chapterYear(s.chapter);
}

// Fork groups (paired missions; completing one locks the other).
enum ForkGroup : int {
    FORK_NONE = -1, FORK_LAKE = 0, FORK_GUNSHOP = 1, FORK_PORT = 2,
    FORK_FERRY = 3, FORK_PEAK = 4
};
inline bool forkResolved(const StoryState& s, int fork) {
    return fork >= 0 && (s.forks & (1 << fork)) != 0;
}

// Mission kinds (only types the engine can actually run).
enum MissionKind : int {
    MK_REACH = 0,    // reach target point
    MK_COLLECT = 1,  // collect N loots anywhere
    MK_ESCORT = 2,   // escort nearest civilian to target point
    MK_BUYGUN = 3,   // own a long gun (bought at a gun shop)
    MK_ESCAPE = 4,   // shake the wanted level back to 0
    MK_DRUG = 5      // secret drug delivery (not in the public mission list)
};

struct StoryMission {
    const char* id;
    int chapter;        // 0..5, -1 = side mission (any chapter)
    const char* siteId; // MapSites id for the target point ("" = anywhere)
    int kind;           // MissionKind
    int reward;         // currency on completion
    int timerSec;       // 0 = no timer
    int needCount;      // collect count / kills needed (kind-specific)
    int fork;           // ForkGroup or FORK_NONE
    int dExposure, dCrime, dRenmai; // cumulative-value effects on completion
};

// Main line: prologue keeps legacy ids m1/m2/m3 so old saves' completed
// lists stay meaningful. Targets are MapSites coordinates (Engine resolves
// siteId -> x/z via MapSites.h).
inline const StoryMission* storyMissions(int& count) {
    static const StoryMission kMissions[] = {
        // id, chapter, site, kind, reward, timer, need, fork, dExp, dCrime, dRenmai
        // 序章前段·大陆准备 1989 (user 2026-12-05 11:42): earn the boat fee,
        // find the snakehead, dodge patrols and board; crossing teleports to
        // the Bihu-shore landing, then the run into the city (m1) follows.
        {"p0_1", 0, "", MK_COLLECT, 800, 0, 3, FORK_NONE, 0, 0, 0},
        {"p0_2", 0, "snakehead", MK_REACH, 0, 0, 0, FORK_NONE, 0, 0, 0},
        {"p0_3", 0, "boat", MK_REACH, 0, 180, 0, FORK_NONE, 1, 0, 0},
        // 序章·上岸 1989: ashore in the suburbs -> run into the city -> safehouse
        {"m1", 0, "safehouse", MK_REACH, 500, 0, 0, FORK_NONE, 0, 0, 0},
        {"m2", 0, "", MK_COLLECT, 1000, 0, 3, FORK_NONE, 0, 0, 0},
        {"m3", 0, "estate_ke", MK_REACH, 1000, 0, 0, FORK_NONE, 0, 0, 1},
        // 第一章·落脚 1990: estate home, garage work, lake negotiation fork
        {"s1_1", 1, "estate_ke", MK_REACH, 1000, 0, 0, FORK_NONE, 0, 0, 1},
        {"s1_2", 1, "garage_ssp", MK_REACH, 2000, 300, 0, FORK_NONE, 0, 0, 0},
        {"s1_3", 1, "estate_ke", MK_ESCORT, 2000, 0, 0, FORK_NONE, 0, 0, 1},
        {"s1_4a", 1, "lake_bihu", MK_REACH, 1500, 0, 0, FORK_LAKE, -1, 0, 2},
        {"s1_4b", 1, "lake_bihu", MK_REACH, 2500, 0, 1, FORK_LAKE, 1, 2, 0},
        // 第二章·第一把枪 1992: earn, choose a gun shop, test fire
        {"s2_1", 2, "", MK_COLLECT, 3000, 0, 3, FORK_NONE, 0, 0, 0},
        {"s2_2a", 2, "gunshop_mk", MK_BUYGUN, 0, 0, 0, FORK_GUNSHOP, 1, 1, 0},
        {"s2_2b", 2, "gunshop_ct", MK_BUYGUN, 0, 0, 0, FORK_GUNSHOP, 0, 0, 1},
        {"s2_3", 2, "sports", MK_REACH, 1000, 0, 0, FORK_NONE, 0, 0, 0},
        // 第三章·码头大活 1994: container port job, fork, hospital run
        {"s3_1", 3, "port_sw", MK_REACH, 5000, 0, 0, FORK_NONE, 1, 1, 0},
        {"s3_2a", 3, "port_sw", MK_REACH, 6000, 0, 0, FORK_PORT, 1, 0, 1},
        {"s3_2b", 3, "port_sw", MK_REACH, 8000, 0, 2, FORK_PORT, 2, 3, 0},
        {"s3_3", 3, "hospital_ke", MK_ESCORT, 3000, 0, 0, FORK_NONE, 0, 0, 2},
        // 第四章·过桥 1996: chase, shake police, ferry fork
        {"s4_1", 4, "sports", MK_REACH, 3000, 240, 0, FORK_NONE, 1, 0, 0},
        {"s4_2", 4, "", MK_ESCAPE, 3000, 0, 0, FORK_NONE, -1, 0, 0},
        {"s4_3a", 4, "pier_central", MK_REACH, 2000, 0, 0, FORK_FERRY, -2, 0, -1},
        {"s4_3b", 4, "police_tst", MK_REACH, 2000, 0, 0, FORK_FERRY, 0, -1, 1},
        // 终章·山顶 1997: final confrontation at the Peak -> ending (1999 epilogue)
        {"s5_1", 5, "peak", MK_REACH, 0, 0, 0, FORK_PEAK, 0, 0, 0},
        // Side missions (renmai; any chapter, one-time)
        {"side_school", -1, "school_ke", MK_ESCORT, 1200, 0, 0, FORK_NONE, 0, 0, 1},
        {"side_hosp", -1, "hospital_ke", MK_REACH, 1200, 0, 0, FORK_NONE, 0, 0, 1},
        {"side_lake", -1, "lake_bihu", MK_REACH, 1000, 0, 0, FORK_NONE, 0, 0, 1},
        {"side_sports", -1, "sports", MK_REACH, 1000, 180, 0, FORK_NONE, 0, 0, 1},
        {"side_marina", -1, "marina_s", MK_REACH, 1500, 0, 0, FORK_NONE, 0, 0, 1},
        // Secret drug run: triggered at the port contact, NOT in the public list.
        {"drug1", -2, "marina_s", MK_DRUG, 50000, 300, 0, FORK_NONE, 2, 3, 0},
    };
    count = (int)(sizeof(kMissions) / sizeof(kMissions[0]));
    return kMissions;
}
inline const StoryMission* storyMissionById(const char* id) {
    int n = 0; const StoryMission* m = storyMissions(n);
    for (int i = 0; i < n; i++) if (std::strcmp(m[i].id, id) == 0) return &m[i];
    return nullptr;
}
// Public list = main line + side missions (drug1 hidden by design).
inline bool missionIsPublic(const StoryMission& m) { return m.chapter >= -1; }

// Apply a mission completion to the cumulative values. Fork missions also
// resolve their fork group. Returns false if the mission id is unknown.
inline bool applyMissionEffects(StoryState& s, const char* missionId) {
    const StoryMission* m = storyMissionById(missionId);
    if (!m) return false;
    s.exposure += m->dExposure;
    s.crime += m->dCrime;
    s.renmai += m->dRenmai;
    if (s.exposure < 0) s.exposure = 0;
    if (s.crime < 0) s.crime = 0;
    if (s.renmai < 0) s.renmai = 0;
    if (m->fork >= 0) s.forks |= (1 << m->fork);
    if (std::strcmp(missionId, "s2_2a") == 0) s.gunShopChoice = 1;
    if (std::strcmp(missionId, "s2_2b") == 0) s.gunShopChoice = 2;
    // Licence: earned by chapter 2 with enough renmai (guarantors) — this is
    // what unlocks the legal Central gun shop.
    if (s.chapter >= 2 && s.renmai >= 2) s.hasLicense = true;
    return true;
}

// Ending determination at the finale (1997 confrontation -> 1999 epilogue).
// Drug-run capture overrides everything (hidden ending D).
inline int decideEnding(const StoryState& s) {
    if (s.drugCaught) return END_SHOT;
    // Residency needs real guarantors and a record that is not dominated by
    // crime/exposure: renmai strictly ahead and at least 4.
    if (s.renmai >= 4 && s.renmai > s.crime && s.renmai > s.exposure) return END_RESIDENCY;
    if (s.crime >= s.exposure && s.crime >= 3) return END_PRISON;
    if (s.exposure >= 3) return END_DEPORT;
    // Fallback by dominant value.
    if (s.crime >= s.exposure) return END_PRISON;
    return END_DEPORT;
}

// ---- Gun shop rules (GTA-style acquisition) ----
// Base prices match the Java WEAPONS table. Mong Kok = black market
// (x1.3, no licence, full range early); Central = legal (x1.0, licence
// required, range unlocks by chapter progress).
inline long gunBasePrice(const char* wid) {
    if (std::strcmp(wid, "akm") == 0) return 12000;
    if (std::strcmp(wid, "m4a1") == 0) return 14000;
    if (std::strcmp(wid, "mp5") == 0) return 9000;
    if (std::strcmp(wid, "s12k") == 0) return 10000;
    if (std::strcmp(wid, "mosin") == 0) return 16000;
    if (std::strcmp(wid, "pistol") == 0) return 3000;
    if (std::strcmp(wid, "knife") == 0) return 1000;
    return 3000;
}
inline int gunUnlockChapter(const char* wid) {
    if (std::strcmp(wid, "pistol") == 0 || std::strcmp(wid, "knife") == 0) return 0;
    if (std::strcmp(wid, "mp5") == 0 || std::strcmp(wid, "s12k") == 0) return 2;
    if (std::strcmp(wid, "akm") == 0 || std::strcmp(wid, "m4a1") == 0) return 3;
    if (std::strcmp(wid, "mosin") == 0) return 4;
    return 0;
}
// shop: 1 = Mong Kok, 2 = Central. Returns price, or -1 if not sold there
// (locked by chapter, or Central without licence).
inline long gunShopPrice(int shop, const char* wid, const StoryState& s) {
    long base = gunBasePrice(wid);
    if (shop == 1) return base * 13 / 10; // black market: dearer, no questions
    if (shop == 2) {
        if (!s.hasLicense) return -1;
        if (s.chapter < gunUnlockChapter(wid)) return -1;
        return base;
    }
    return base;
}
inline long ammoPrice(const char* wid) { // per reserve refill (2 magazines)
    if (std::strcmp(wid, "knife") == 0) return -1;
    return gunBasePrice(wid) / 10;
}
inline bool isLongGun(const char* wid) {
    return std::strcmp(wid, "akm") == 0 || std::strcmp(wid, "m4a1") == 0 ||
           std::strcmp(wid, "mp5") == 0 || std::strcmp(wid, "s12k") == 0 ||
           std::strcmp(wid, "mosin") == 0;
}

// ---- Secret drug run rules ----
// Fastest money in the game, but during the run police are denser/faster
// and being caught even once (surrounded or shot) ends the game (ending D).
inline int drugReward() { return 50000; }
inline float drugPoliceSpeedMul() { return 1.4f; }
inline float drugDetectDist() { return 60.0f; } // vs 45 normal
inline int drugWantedFloor() { return 2; }      // wanted never drops below this mid-run
// Pure trigger check: caught during the run -> hidden ending; completing
// the run uncaught never triggers it.
inline int drugRunOutcome(bool caughtDuringRun, bool completed) {
    if (caughtDuringRun) return END_SHOT;
    (void)completed;
    return END_NONE;
}

} // namespace nova
