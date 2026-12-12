// CGTE 0.9.9 host tests: LAN multiplayer (encode/decode + real UDP loopback
// host+client in one process on 127.0.0.1).
// Build: g++ -std=c++17 -I app/src/main/cpp tools/test_lan_099.cpp app/src/main/cpp/engine/LanNet.cpp -o /tmp/test_lan_099 -pthread
#include "engine/LanNet.h"
#include <chrono>
#include <cstdio>
#include <cstring>
#include <thread>
#include <arpa/inet.h>
#include <sys/socket.h>
#include <unistd.h>
using namespace nova;
static int fails = 0, total = 0;
#define CHECK(cond, msg) do { total++; if (!(cond)) { fails++; std::printf("FAIL: %s\n", msg); } else std::printf("ok: %s\n", msg); } while (0)
static double nowSec() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }

int main() {
    // ---- packet encode/decode ----
    LanPlayer p; p.id = 3; p.team = 1; p.name = "测试玩家"; p.x = 12.5f; p.y = 4.0f; p.z = -7.25f;
    p.yaw = 1.2f; p.pitch = -0.3f; p.stance = 1; p.weapon = 2; p.hp = 77; p.dead = false;
    auto enc = LanSession::encodePlayer(p);
    LanPlayer q; size_t off = 0;
    CHECK(LanSession::decodePlayer(enc.data(), enc.size(), off, q), "player encode/decode round trip");
    CHECK(q.id == 3 && q.team == 1 && q.name == "测试玩家" && q.hp == 77 && q.weapon == 2, "player fields preserved");
    CHECK(q.x == 12.5f && q.z == -7.25f && q.stance == 1, "player position/stance preserved");
    LanEvent e; e.kind = 2; e.from = 1; e.to = 3; e.dmg = 34;
    auto ee = LanSession::encodeEvent(e);
    LanEvent e2; CHECK(LanSession::decodeEvent(ee.data(), ee.size(), e2) && e2.kind == 2 && e2.dmg == 34, "event encode/decode");
    uint8_t t = 0;
    CHECK(!LanSession::checkHeader((const uint8_t*)"xx", 2, t), "bad header rejected");
    // truncated player decode fails gracefully
    size_t off2 = 0; LanPlayer bad;
    CHECK(!LanSession::decodePlayer(enc.data(), 3, off2, bad), "truncated player rejected");

    // ---- environment probe: some sandboxes block UDP sendto (EPERM) ----
    bool udpOk = false;
    {
        int s = ::socket(AF_INET, SOCK_DGRAM, 0);
        if (s >= 0) {
            sockaddr_in dst{}; dst.sin_family = AF_INET; dst.sin_port = htons(LAN_GAME_PORT);
            inet_pton(AF_INET, "127.0.0.1", &dst.sin_addr);
            udpOk = ::sendto(s, "x", 1, 0, (sockaddr*)&dst, sizeof(dst)) >= 0;
            ::close(s);
        }
    }
    if (!udpOk) {
        std::printf("SKIP: UDP sendto blocked in this environment (sandbox EPERM); socket loopback not run.\n");
        std::printf("      Codec + graceful-failure paths above still validated; two-phone device test required.\n");
        // graceful failure still exercised below via lone join attempt
        LanSession lone; std::string err2;
        CHECK(!lone.join("127.0.0.1", "孤独", err2) && !err2.empty(), "join with no reachable host fails with message, no crash");
        std::printf("%s: %d/%d passed (socket part skipped)\n", fails ? "FAILURES" : "ALL PASS", total - fails, total);
        return fails ? 1 : 0;
    }

    // ---- real loopback: host + client ----
    LanSession host, client;
    std::string err;
    CHECK(host.startHost("房主", 1, 0, err), "host starts on game port");
    if (!host.active()) { std::printf("%s: %d/%d\n", "ABORT", total - fails, total); return 1; }
    std::thread hostTick([&] {
        LanPlayer me; me.name = "房主"; me.x = 0; me.y = 4; me.z = 0; me.hp = 100;
        std::vector<LanEvent> ev;
        while (host.active()) { host.tick(nowSec(), me, ev); std::this_thread::sleep_for(std::chrono::milliseconds(16)); }
    });
    bool joined = client.join("127.0.0.1", "客人", err);
    CHECK(joined, "client joins host via loopback");
    CHECK(client.myTeam() == 1, "first joiner assigned team B");
    // tick client, verify host sees remote and client sees host in snapshot
    LanPlayer cme; cme.name = "客人"; cme.x = 5; cme.y = 4; cme.z = 5; cme.hp = 100;
    std::vector<LanEvent> cev;
    bool hostSees = false, clientSees = false;
    for (int i = 0; i < 100; i++) {
        client.tick(nowSec(), cme, cev);
        std::this_thread::sleep_for(std::chrono::milliseconds(16));
        auto hr = host.remotes();
        if (!hr.empty() && hr[0].name == "客人") hostSees = true;
        auto cr = client.remotes();
        if (!cr.empty() && cr[0].name == "房主") clientSees = true;
        if (hostSees && clientSees) break;
    }
    CHECK(hostSees, "host sees client state");
    CHECK(clientSees, "client sees host in snapshot");

    // hit event: client shoots host -> host hp drops, event relayed to client
    LanEvent hit; hit.kind = 2; hit.from = client.myId(); hit.to = host.myId(); hit.dmg = 40;
    client.sendEvent(hit);
    bool hpDropped = false;
    for (int i = 0; i < 100; i++) {
        client.tick(nowSec(), cme, cev);
        std::this_thread::sleep_for(std::chrono::milliseconds(16));
        auto cr = client.remotes();
        if (!cr.empty() && cr[0].hp == 60) { hpDropped = true; break; }
    }
    CHECK(hpDropped, "hit applied by host (hp 100->60) and synced to client");

    // lethal hit -> death + score for team B
    LanEvent kill; kill.kind = 2; kill.from = client.myId(); kill.to = host.myId(); kill.dmg = 200;
    client.sendEvent(kill);
    bool died = false, scored = false;
    for (int i = 0; i < 100; i++) {
        client.tick(nowSec(), cme, cev);
        std::this_thread::sleep_for(std::chrono::milliseconds(16));
        auto cr = client.remotes();
        if (!cr.empty() && cr[0].dead) died = true;
        int sa = 0, sb = 0; client.scores(sa, sb);
        if (sb == 1) scored = true;
        if (died && scored) break;
    }
    CHECK(died, "lethal hit -> death synced");
    CHECK(scored, "score B=1 after kill");

    // disconnect: client leaves, host drops remote
    client.stop();
    bool dropped = false;
    for (int i = 0; i < 60; i++) {
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
        if (host.remotes().empty()) { dropped = true; break; }
    }
    CHECK(dropped, "host drops disconnected client");
    host.stop();
    hostTick.join();
    CHECK(!host.active() && !client.active(), "sessions stop cleanly");

    // version mismatch: joining a nonexistent host fails gracefully (no crash)
    LanSession lone;
    std::string err2;
    bool j = lone.join("127.0.0.1", "孤独", err2);
    CHECK(!j && !err2.empty(), "join with no host fails with message, no crash");

    std::printf("%s: %d/%d passed\n", fails ? "FAILURES" : "ALL PASS", total - fails, total);
    return fails ? 1 : 0;
}
