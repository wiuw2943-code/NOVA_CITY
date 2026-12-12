// CGTE 0.9.9 host tests: crafting, smelting, tool tiers, dig power, drops,
// enchanting options + XP levels, starter kit. Header-only Crafting.h.
// Build: g++ -std=c++17 -I app/src/main/cpp tools/test_craft_099.cpp -o /tmp/test_craft_099
#include "engine/Crafting.h"
#include "engine/Voxel.h"
#include <cstdio>
#include <cstring>
using namespace nova;
static int fails = 0, total = 0;
#define CHECK(cond, msg) do { total++; if (!(cond)) { fails++; std::printf("FAIL: %s\n", msg); } else std::printf("ok: %s\n", msg); } while (0)

int main() {
    int inv[INV_SIZE] = {};
    // starter kit
    giveStarterKit(inv);
    CHECK(inv[BLK_PLANK] == 32 && inv[BLK_DIRT] == 64 && inv[ITEM_STICK] == 8, "starter kit generous");
    CHECK(inv[50] == 1, "starter kit has wooden pickaxe");

    // recipe 0: log -> 4 planks
    std::memset(inv, 0, sizeof(inv)); inv[BLK_WOOD] = 1;
    CHECK(canCraft(inv, 0), "can craft planks from log");
    CHECK(applyCraft(inv, 0) && inv[BLK_WOOD] == 0 && inv[BLK_PLANK] == 4, "log -> 4 planks consumed/produced");
    CHECK(!applyCraft(inv, 0), "cannot craft without ingredients");

    // recipe 3: 4 planks -> crafting table (basic)
    std::memset(inv, 0, sizeof(inv)); inv[BLK_PLANK] = 4;
    CHECK(applyCraft(inv, 3) && inv[BLK_TABLE] == 1 && inv[BLK_PLANK] == 0, "4 planks -> crafting table");

    // recipe 22: wooden pickaxe (table-gated flag only; applyCraft does not gate)
    std::memset(inv, 0, sizeof(inv)); inv[BLK_PLANK] = 3; inv[ITEM_STICK] = 2;
    CHECK(kRecipes[22].needTable, "wooden pickaxe recipe is table-gated");
    CHECK(applyCraft(inv, 22) && inv[50] == 1, "wooden pickaxe crafted");

    // smelts
    std::memset(inv, 0, sizeof(inv)); inv[BLK_SAND] = 2;
    CHECK(applySmelt(inv, 0) && inv[BLK_SAND] == 1 && inv[BLK_GLASS] == 1, "smelt sand -> glass");
    std::memset(inv, 0, sizeof(inv)); inv[BLK_IRON_ORE] = 1;
    CHECK(applySmelt(inv, 1) && inv[ITEM_IRON_INGOT] == 1, "smelt iron ore -> ingot");

    // tool tiers / dig power gating
    CHECK(toolTier(50) == 1 && toolTier(51) == 2 && toolTier(52) == 3, "pickaxe tiers wood/stone/iron");
    CHECK(blockDigPowerNeeded(BLK_STONE) == 1, "stone needs pickaxe power 1");
    CHECK(blockDigPowerNeeded(BLK_IRON_ORE) == 2, "iron ore needs power 2");
    CHECK(blockDigPowerNeeded(BLK_DIAMOND_ORE) == 3, "diamond ore needs power 3");
    CHECK(blockDigPowerNeeded(BLK_BEDROCK) == 99, "bedrock unbreakable (99)");
    CHECK(blockDigPowerNeeded(BLK_DIRT) == 0, "dirt diggable by hand");

    // drops
    int did, dcnt;
    blockDrop(BLK_STONE, did, dcnt); CHECK(did == BLK_COBBLE && dcnt == 1, "stone drops cobblestone");
    blockDrop(BLK_COAL_ORE, did, dcnt); CHECK(did == ITEM_COAL, "coal ore drops coal");
    blockDrop(BLK_DIAMOND_ORE, did, dcnt); CHECK(did == ITEM_DIAMOND, "diamond ore drops diamond");
    blockDrop(BLK_GLASS, did, dcnt); CHECK(dcnt == 0, "glass drops nothing");
    blockDrop(BLK_GRASS, did, dcnt); CHECK(did == BLK_DIRT, "grass drops dirt");

    // XP
    CHECK(blockXp(BLK_COAL_ORE) == 2 && blockXp(BLK_DIAMOND_ORE) == 8, "ore XP values");
    CHECK(xpLevel(0) == 0 && xpLevel(5) == 1 && xpLevel(20) == 2 && xpLevel(45) == 3, "xp level curve sqrt(xp/5)");
    CHECK(xpForLevel(3) == 45, "xp for level 3 = 45");

    // enchant options per tool kind
    int opts[3];
    CHECK(enchantOptions(50, opts) == 3 && opts[0] == ENCH_EFFICIENCY && opts[1] == ENCH_FORTUNE, "pickaxe options: efficiency/fortune/unbreaking");
    CHECK(enchantOptions(59, opts) == 3 && opts[0] == ENCH_SHARPNESS, "sword options start with sharpness");
    CHECK(enchantOptions(7, opts) == 0, "non-tool has no enchant options");
    CHECK(toolDamage(61) > toolDamage(60) && toolDamage(60) > toolDamage(59), "sword damage scales with tier");
    CHECK(toolMaxDurability(52) == 251 && toolMaxDurability(50) == 60, "durability values");

    std::printf("%s: %d/%d passed\n", fails ? "FAILURES" : "ALL PASS", total - fails, total);
    return fails ? 1 : 0;
}
