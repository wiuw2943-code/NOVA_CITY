// Host test for StoryRule (story round 2026-12-05)
// Build: g++ -std=c++17 -I app/src/main/cpp -I app/src/main/cpp/engine tools/test_story.cpp -o /tmp/test_story
#include "StoryRule.h"
#include "MapSites.h"
#include <cassert>
#include <cstdio>
#include <set>
#include <string>
using namespace nova;
int main() {
    int n = 0;
    // 1) Timeline: 1989 prologue -> 1997 finale, epilogue 1999
    { assert(chapterYear(0) == 1989 && chapterYear(5) == 1997);
      assert(chapterYear(1) == 1990 && chapterYear(2) == 1992);
      assert(chapterYear(3) == 1994 && chapterYear(4) == 1996);
      assert(epilogueYear() == 1999);
      StoryState s; assert(storyYear(s) == 1989);
      s.ending = END_RESIDENCY; assert(storyYear(s) == 1999); n++; }
    // 2) Mission table sanity: unique ids, every siteId resolves in MapSites,
    //    drug1 exists but is not public, legacy m1-m3 are the prologue
    { int c = 0; const StoryMission* m = storyMissions(c);
      std::set<std::string> ids;
      for (int i = 0; i < c; i++) {
          assert(ids.insert(m[i].id).second);
          if (m[i].siteId[0]) assert(siteById(m[i].siteId));
      }
      assert(storyMissionById("m1") && storyMissionById("m1")->chapter == 0);
      // Mainland prep segment (1989): earn fee -> snakehead -> board
      assert(storyMissionById("p0_1") && storyMissionById("p0_1")->kind == MK_COLLECT);
      assert(storyMissionById("p0_2") && storyMissionById("p0_3"));
      assert(siteById("mainland") && siteById("snakehead") && siteById("boat"));
      assert(siteById("mainland")->z < -1400); // north-edge mainland side
      assert(storyMissionById("m2") && storyMissionById("m3"));
      const StoryMission* drug = storyMissionById("drug1");
      assert(drug && !missionIsPublic(*drug) && drug->kind == MK_DRUG);
      assert(drug->reward == drugReward() && drug->reward >= 50000); n++; }
    // 3) Fork pairs: each fork group has exactly 2 missions, resolving works
    { int c = 0; const StoryMission* m = storyMissions(c);
      for (int f = 0; f <= 4; f++) {
          int cnt = 0; for (int i = 0; i < c; i++) if (m[i].fork == f) cnt++;
          if (f == FORK_PEAK) assert(cnt == 1); else assert(cnt == 2);
      }
      StoryState s; assert(!forkResolved(s, FORK_LAKE));
      assert(applyMissionEffects(s, "s1_4a"));
      assert(forkResolved(s, FORK_LAKE) && s.renmai == 2 && s.exposure == 0); n++; }
    // 4) Ending A path: high exposure, low renmai -> deported (1999 look-back)
    { StoryState s; s.chapter = 5;
      applyMissionEffects(s, "s1_4b");   // lake fight: exp+1 crime+2
      applyMissionEffects(s, "s3_1");    // port job: exp+1 crime+1
      applyMissionEffects(s, "s4_1");    // chase: exp+1
      assert(s.exposure == 3 && s.crime == 3);
      // exposure ties crime but neither dominates renmai rule; crime>=exp -> prison
      // so add one more exposure-only step to force deport:
      s.exposure += 1;
      assert(decideEnding(s) == END_DEPORT); n++; }
    // 5) Ending B path: crime-heavy -> prison
    { StoryState s; s.chapter = 5;
      applyMissionEffects(s, "s1_4b");   // crime 2
      applyMissionEffects(s, "s3_2b");   // port shootout: crime+3 exp+2
      assert(s.crime == 5 && s.exposure == 3);
      assert(decideEnding(s) == END_PRISON); n++; }
    // 6) Ending C path: renmai-heavy -> residency
    { StoryState s; s.chapter = 5;
      applyMissionEffects(s, "m3");      // renmai 1
      applyMissionEffects(s, "s1_1");    // renmai 2
      applyMissionEffects(s, "s1_3");    // renmai 3
      applyMissionEffects(s, "s1_4a");   // renmai 5
      applyMissionEffects(s, "s3_3");    // renmai 7
      applyMissionEffects(s, "side_school"); // renmai 8
      assert(s.renmai >= 4 && s.renmai > s.crime && s.renmai > s.exposure);
      assert(decideEnding(s) == END_RESIDENCY); n++; }
    // 7) Hidden ending D: drug capture overrides everything; uncaught run
    //    never triggers it
    { StoryState s; s.renmai = 99; s.drugCaught = true;
      assert(decideEnding(s) == END_SHOT);
      assert(drugRunOutcome(true, false) == END_SHOT);
      assert(drugRunOutcome(false, true) == END_NONE);
      StoryState t; applyMissionEffects(t, "drug1");
      assert(t.crime == 3 && t.exposure == 2 && decideEnding(t) != END_SHOT); n++; }
    // 8) Gun shops: MK dearer no licence; Central needs licence + chapter unlock
    { StoryState s; // chapter 0, no licence
      assert(gunShopPrice(1, "pistol", s) == 3900);
      assert(gunShopPrice(2, "pistol", s) == -1);
      s.hasLicense = true;
      assert(gunShopPrice(2, "pistol", s) == 3000);
      assert(gunShopPrice(2, "mosin", s) == -1); // unlocks chapter 4
      s.chapter = 4;
      assert(gunShopPrice(2, "mosin", s) == 16000);
      assert(gunShopPrice(1, "mosin", s) == 20800); // black market sells anytime
      assert(isLongGun("akm") && !isLongGun("pistol"));
      assert(ammoPrice("akm") == 1200 && ammoPrice("knife") == -1); n++; }
    // 9) Licence earned via renmai by chapter 2; gun-shop choice recorded
    { StoryState s; s.chapter = 2;
      applyMissionEffects(s, "s1_4a"); // renmai 2 -> licence
      assert(s.hasLicense);
      applyMissionEffects(s, "s2_2b");
      assert(s.gunShopChoice == 2 && forkResolved(s, FORK_GUNSHOP)); n++; }
    // 10) Unknown mission id rejected; values never go negative
    { StoryState s; assert(!applyMissionEffects(s, "nope"));
      applyMissionEffects(s, "s4_3a"); // exposure -2 from 0
      assert(s.exposure == 0); n++; }
    std::printf("test_story: %d checks passed\n", n);
    return 0;
}
