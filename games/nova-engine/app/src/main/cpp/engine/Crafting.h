#pragma once
// CGTE 0.9.9: Minecraft-1.12-INSPIRED items/crafting/smelting/enchanting.
// All names/recipes/textures are original CGTE content (generic block/item
// concepts only; no Mojang assets). Header-only so host tests can exercise
// the rules without the full engine.
//
// Item id space (shared by blocks and items; inventory is int[INV_SIZE]):
//   Blocks (placeable): 1草 2泥土 3石头 4原木 5树叶 6沙子 7木板 8玻璃 9砖块
//     10基岩 12圆石 13沙砾 14砂岩 15石砖 16羊毛白 17羊毛红 18羊毛蓝 19羊毛黄
//     20羊毛绿 21混凝土 22水 23火把 24梯子 25栅栏 26木门 27煤矿 28铁矿
//     29金矿 30钻石矿 31工作台 32熔炉 33箱子 34床 35附魔台 36黑曜石 37花
//   Items: 11木棍 40煤炭 42钻石 43铁锭 44金锭 45书 46猪肉 47牛肉 48腐肉 49骨头
//   Tools: 50木镐 51石镐 52铁镐 53木斧 54石斧 55铁斧 56木锹 57石锹 58铁锹
//          59木剑 60石剑 61铁剑
#include <cstdint>
#include <cmath>
namespace nova {

constexpr int INV_SIZE = 64;
constexpr int ITEM_STICK = 11;
constexpr int ITEM_COAL = 40, ITEM_DIAMOND = 42, ITEM_IRON_INGOT = 43, ITEM_GOLD_INGOT = 44;
constexpr int ITEM_BOOK = 45, ITEM_PORK = 46, ITEM_BEEF = 47, ITEM_ROTTEN = 48, ITEM_BONE = 49;

inline bool isTool(int id) { return id >= 50 && id <= 61; }
inline int toolTier(int id) { // 1 wood, 2 stone, 3 iron; 0 = not a tool
    if (id == 50 || id == 53 || id == 56 || id == 59) return 1;
    if (id == 51 || id == 54 || id == 57 || id == 60) return 2;
    if (id == 52 || id == 55 || id == 58 || id == 61) return 3;
    return 0;
}
inline int toolKind(int id) { // 0 pickaxe, 1 axe, 2 shovel, 3 sword, -1 none
    if (id >= 50 && id <= 52) return 0;
    if (id >= 53 && id <= 55) return 1;
    if (id >= 56 && id <= 58) return 2;
    if (id >= 59 && id <= 61) return 3;
    return -1;
}
inline int toolMaxDurability(int id) {
    int t = toolTier(id); return t == 1 ? 60 : (t == 2 ? 132 : (t == 3 ? 251 : 0));
}
inline int toolDamage(int id) { // melee damage
    int t = toolTier(id), k = toolKind(id);
    if (k == 3) return t == 1 ? 4 : (t == 2 ? 5 : 6); // swords
    if (k == 1) return t == 1 ? 3 : (t == 2 ? 4 : 5); // axes
    return t > 0 ? 2 : 1;
}
// Minimum pickaxe power to dig a block (0 = by hand). digPower = pickaxe tier
// + efficiency enchant level. Bedrock is never diggable (power 99).
inline int blockDigPowerNeeded(int block) {
    switch (block) {
        case 10: return 99;             // 基岩
        case 3: case 12: case 9: case 14: case 15: case 21: case 27: return 1; // 石/圆石/砖/砂岩/石砖/混凝土/煤矿
        case 28: return 2;              // 铁矿 needs stone pick
        case 29: case 30: case 36: return 3; // 金矿/钻石矿/黑曜石 need iron pick
        default: return 0;
    }
}
// What digging a block drops (item id, count). 0 = nothing.
inline void blockDrop(int block, int& outId, int& outCnt) {
    outId = block; outCnt = 1;
    switch (block) {
        case 1: outId = 2; break;        // 草 -> 泥土
        case 3: outId = 12; break;       // 石头 -> 圆石
        case 8: outId = 0; outCnt = 0; break; // 玻璃 -> nothing
        case 27: outId = ITEM_COAL; break;    // 煤矿 -> 煤炭
        case 30: outId = ITEM_DIAMOND; break; // 钻石矿 -> 钻石
        case 22: outId = 0; outCnt = 0; break; // 水 not diggable
        default: break;
    }
}
inline int blockXp(int block) { // XP for mining ores (survival)
    switch (block) { case 27: return 2; case 28: return 3; case 29: return 5; case 30: return 8; default: return 0; }
}

struct Recipe {
    int inId[3]; int inCnt[3];
    int outId; int outCnt;
    bool needTable; // requires a crafting table nearby (or creative)
    const char* name;
};
// Blocks: 1草 2泥土 3石头 4原木 5树叶 6沙子 7木板 8玻璃 9砖块 12圆石 13沙砾
// 14砂岩 15石砖 16-20羊毛 21混凝土 23火把 24梯子 25栅栏 26木门 31工作台
// 32熔炉 33箱子 34床 35附魔台 36黑曜石 37花; items 11木棍 40煤炭 42钻石 43铁锭 45书
inline const Recipe kRecipes[] = {
    {{4,-1,-1},{1,0,0}, 7,4, false, "原木×1 → 木板×4"},
    {{7,-1,-1},{2,0,0}, 11,4, false, "木板×2 → 木棍×4"},
    {{11,40,-1},{1,1,0}, 23,4, false, "木棍×1 + 煤炭×1 → 火把×4"},
    {{7,-1,-1},{4,0,0}, 31,1, false, "木板×4 → 工作台×1"},
    {{2,5,-1},{1,1,0}, 1,1, false, "泥土×1 + 树叶×1 → 草×1"},
    {{5,-1,-1},{4,0,0}, 2,1, false, "树叶×4 → 泥土×1（堆肥）"},
    {{6,-1,-1},{4,0,0}, 14,1, true, "沙子×4 → 砂岩×1"},
    {{3,-1,-1},{4,0,0}, 15,4, true, "石头×4 → 石砖×4"},
    {{6,13,3},{2,2,1}, 21,2, true, "沙子×2 + 沙砾×2 + 石头×1 → 混凝土×2"},
    {{12,-1,-1},{8,0,0}, 32,1, true, "圆石×8 → 熔炉×1"},
    {{7,-1,-1},{8,0,0}, 33,1, true, "木板×8 → 箱子×1"},
    {{7,16,-1},{3,3,0}, 34,1, true, "木板×3 + 白羊毛×3 → 床×1"},
    {{11,-1,-1},{7,0,0}, 24,3, true, "木棍×7 → 梯子×3"},
    {{7,11,-1},{4,2,0}, 25,3, true, "木板×4 + 木棍×2 → 栅栏×3"},
    {{7,-1,-1},{6,0,0}, 26,1, true, "木板×6 → 木门×1"},
    {{7,5,-1},{2,2,0}, 45,1, true, "木板×2 + 树叶×2 → 书×1"},
    {{3,8,-1},{4,2,0}, 36,2, true, "石头×4 + 玻璃×2 → 黑曜石×2"},
    {{36,45,42},{4,1,2}, 35,1, true, "黑曜石×4 + 书×1 + 钻石×2 → 附魔台×1"},
    {{16,37,-1},{1,1,0}, 17,1, false, "白羊毛×1 + 花×1 → 红羊毛×1"},
    {{16,37,-1},{1,1,0}, 18,1, false, "白羊毛×1 + 花×1 → 蓝羊毛×1"},
    {{16,37,-1},{1,1,0}, 19,1, false, "白羊毛×1 + 花×1 → 黄羊毛×1"},
    {{16,37,-1},{1,1,0}, 20,1, false, "白羊毛×1 + 花×1 → 绿羊毛×1"},
    // tools: pickaxe/axe/shovel/sword in wood(7)/stone(12)/iron(43)
    {{7,11,-1},{3,2,0}, 50,1, true, "木板×3 + 木棍×2 → 木镐"},
    {{12,11,-1},{3,2,0}, 51,1, true, "圆石×3 + 木棍×2 → 石镐"},
    {{43,11,-1},{3,2,0}, 52,1, true, "铁锭×3 + 木棍×2 → 铁镐"},
    {{7,11,-1},{3,2,0}, 53,1, true, "木板×3 + 木棍×2 → 木斧"},
    {{12,11,-1},{3,2,0}, 54,1, true, "圆石×3 + 木棍×2 → 石斧"},
    {{43,11,-1},{3,2,0}, 55,1, true, "铁锭×3 + 木棍×2 → 铁斧"},
    {{7,11,-1},{1,2,0}, 56,1, true, "木板×1 + 木棍×2 → 木锹"},
    {{12,11,-1},{1,2,0}, 57,1, true, "圆石×1 + 木棍×2 → 石锹"},
    {{43,11,-1},{1,2,0}, 58,1, true, "铁锭×1 + 木棍×2 → 铁锹"},
    {{7,11,-1},{2,1,0}, 59,1, true, "木板×2 + 木棍×1 → 木剑"},
    {{12,11,-1},{2,1,0}, 60,1, true, "圆石×2 + 木棍×1 → 石剑"},
    {{43,11,-1},{2,1,0}, 61,1, true, "铁锭×2 + 木棍×1 → 铁剑"},
};
constexpr int kRecipeCount = (int)(sizeof(kRecipes) / sizeof(kRecipes[0]));

inline bool canCraft(const int inv[INV_SIZE], int idx) {
    if (idx < 0 || idx >= kRecipeCount) return false;
    const Recipe& r = kRecipes[idx];
    for (int i = 0; i < 3; i++) {
        if (r.inId[i] < 0) continue;
        if (r.inId[i] >= INV_SIZE || inv[r.inId[i]] < r.inCnt[i]) return false;
    }
    return true;
}
inline bool applyCraft(int inv[INV_SIZE], int idx) {
    if (!canCraft(inv, idx)) return false;
    const Recipe& r = kRecipes[idx];
    for (int i = 0; i < 3; i++) if (r.inId[i] >= 0) inv[r.inId[i]] -= r.inCnt[i];
    inv[r.outId] += r.outCnt;
    return true;
}

// Smelting (furnace): input block/item -> output. Requires furnace nearby.
struct Smelt { int inId; int outId; const char* name; };
inline const Smelt kSmelts[] = {
    {6, 8, "沙子 → 玻璃"},
    {28, 43, "铁矿 → 铁锭"},
    {29, 44, "金矿 → 金锭"},
    {12, 3, "圆石 → 石头"},
    {2, 9, "泥土 → 砖块"},
    {4, 40, "原木 → 煤炭（木炭）"},
};
constexpr int kSmeltCount = (int)(sizeof(kSmelts) / sizeof(kSmelts[0]));
inline bool applySmelt(int inv[INV_SIZE], int idx) {
    if (idx < 0 || idx >= kSmeltCount) return false;
    const Smelt& s = kSmelts[idx];
    if (inv[s.inId] < 1) return false;
    inv[s.inId] -= 1; inv[s.outId] += 1; return true;
}

// --- Enchanting （附魔）: original names/effects, 1.12-style concepts. ---
// Stored per tool item-id (one instance per tool type — documented simplification).
enum EnchantType : int { ENCH_NONE = 0, ENCH_EFFICIENCY, ENCH_SHARPNESS, ENCH_PROTECTION, ENCH_UNBREAKING, ENCH_FORTUNE };
struct Enchant { int type{0}; int level{0}; }; // level 1..3
inline const char* enchantName(int t) {
    switch (t) {
        case ENCH_EFFICIENCY: return "效率";
        case ENCH_SHARPNESS: return "锋利";
        case ENCH_PROTECTION: return "保护";
        case ENCH_UNBREAKING: return "耐久";
        case ENCH_FORTUNE: return "时运";
        default: return "无";
    }
}
// Which enchants a tool kind can receive (0 pick,1 axe,2 shovel,3 sword).
inline int enchantOptions(int toolId, int out[3]) {
    int k = toolKind(toolId);
    if (k == 0) { out[0] = ENCH_EFFICIENCY; out[1] = ENCH_FORTUNE; out[2] = ENCH_UNBREAKING; return 3; }
    if (k == 1) { out[0] = ENCH_EFFICIENCY; out[1] = ENCH_SHARPNESS; out[2] = ENCH_UNBREAKING; return 3; }
    if (k == 2) { out[0] = ENCH_EFFICIENCY; out[1] = ENCH_UNBREAKING; out[2] = ENCH_PROTECTION; return 3; }
    if (k == 3) { out[0] = ENCH_SHARPNESS; out[1] = ENCH_PROTECTION; out[2] = ENCH_UNBREAKING; return 3; }
    return 0;
}
// XP: level = floor(sqrt(xp/5)); xp needed to REACH level n = 5*n*n.
inline int xpLevel(int xp) { return xp <= 0 ? 0 : (int)std::sqrt((double)xp / 5.0); }
inline int xpForLevel(int n) { return 5 * n * n; }

// Survival starting kit (generous, so the flat test world is playable at once).
inline void giveStarterKit(int inv[INV_SIZE]) {
    inv[1] += 32; inv[2] += 64; inv[3] += 32; inv[4] += 16; inv[5] += 8;
    inv[6] += 16; inv[7] += 32; inv[8] += 8; inv[12] += 16; inv[11] += 8;
    inv[50] += 1; // 木镐 so stone/coal are diggable immediately
}
} // namespace nova
