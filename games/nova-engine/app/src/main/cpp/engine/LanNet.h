#pragma once
// CGTE 0.9.9: LAN multiplayer （局域网联机） — real UDP transport behind the
// 0.9.8 NetInterface idea. No cloud server, no accounts: phones on the same
// WiFi find each other by UDP broadcast and play host-relayed.
//
// Protocol (all packets little-endian, max ~1200 bytes):
//   header: 'C' 'G' | protoVer u8 | type u8
//   DISCOVER(1): broadcast to port 29198, body empty. Any host replies
//                ANNOUNCE to the sender.
//   ANNOUNCE(2): hostName[24] | players u8 | worldMode u8 | gameMode u8
//   JOIN(3):     buildVer u16 | name[24]        (client -> host, port 29199)
//   JOIN_ACK(4): playerId u8 (0xFF = rejected) | team u8 | reason u8
//                reason: 0 ok, 1 version mismatch, 2 room full
//   STATE(5):    playerId u8 | x,y,z,yaw,pitch f32 | stance u8 | weapon u8
//                | hp i16 | dead u8            (client -> host, 15 Hz)
//   SNAPSHOT(6): scoreA u16 | scoreB u16 | count u8 | count * PlayerState
//                (host -> all clients, 15 Hz; includes the host itself)
//   EVENT(7):    kind u8 (1=fire,2=hit,3=death) | from u8 | to u8 | dmg i16
//   LEAVE(8):    playerId u8
// PlayerState (in SNAPSHOT): id u8 | team u8 | name[16] | x,y,z,yaw,pitch f32
//                | stance u8 | weapon u8 | hp i16 | dead u8
//
// Trust model (documented honestly): hits are reported by the shooter's
// client; the HOST owns hp/score/death and validates them. Good enough for
// friendly LAN play; not cheat-proof against a modified client.
#include <cstdint>
#include <string>
#include <vector>
#include <mutex>
#include <thread>
#include <atomic>
namespace nova {

constexpr uint8_t LAN_PROTO_VER = 1;
constexpr uint16_t LAN_BUILD_VER = 199; // 0.9.9
constexpr int LAN_DISCOVER_PORT = 29198;
constexpr int LAN_GAME_PORT = 29199;
constexpr int LAN_MAX_PLAYERS = 8;

struct LanPlayer {
    uint8_t id{0};
    uint8_t team{0}; // 0 = A, 1 = B
    std::string name;
    float x{0}, y{0}, z{0}, yaw{0}, pitch{0};
    uint8_t stance{0}, weapon{0};
    int16_t hp{100};
    bool dead{false};
    double lastSeen{0}; // host-side timeout bookkeeping (seconds, monotonic)
    std::string addr;   // host-side: "ip:port" of this client
};

struct LanEvent {
    uint8_t kind{0}; // 1 fire, 2 hit, 3 death
    uint8_t from{0}, to{0};
    int16_t dmg{0};
};

struct LanHostInfo {
    std::string name;
    std::string ip;
    int players{0};
    int worldMode{0}, gameMode{0};
};

class LanSession {
public:
    ~LanSession() { stop(); }
    // Host: bind game port + answer discovery. name shown in room list.
    bool startHost(const std::string& name, int worldMode, int gameMode, std::string& err);
    // Client: join host at ip (game port). Blocks up to ~2s for JOIN_ACK.
    bool join(const std::string& ip, const std::string& name, std::string& err);
    void stop();
    bool active() const { return running_; }
    bool isHost() const { return host_; }
    uint8_t myId() const { return myId_; }
    uint8_t myTeam() const { return myTeam_; }
    std::string status() const; // Simplified Chinese status line for UI

    // Called every frame by Engine (game thread). Sends local state at 15Hz,
    // drains socket, updates the remote player table. Never throws.
    void tick(double nowSec, const LanPlayer& local, std::vector<LanEvent>& outEvents);
    void sendEvent(const LanEvent& ev);
    // Snapshot of all OTHER players (host: all clients; client: from snapshot).
    std::vector<LanPlayer> remotes() const;
    void scores(int& a, int& b) const { a = scoreA_; b = scoreB_; }

    // Discovery: broadcast + collect ANNOUNCE replies for waitMs.
    static std::vector<LanHostInfo> discover(int waitMs);
    static std::string localIp(); // first non-loopback IPv4, "" if none

    // Packet encode/decode helpers (host-tested without sockets).
    static std::vector<uint8_t> encodePlayer(const LanPlayer& p);
    static bool decodePlayer(const uint8_t* d, size_t n, size_t& off, LanPlayer& p);
    static std::vector<uint8_t> encodeEvent(const LanEvent& e);
    static bool decodeEvent(const uint8_t* d, size_t n, LanEvent& e);
    static bool checkHeader(const uint8_t* d, size_t n, uint8_t& type);

private:
    void netThread();
    void handlePacket(const uint8_t* d, size_t n, const std::string& fromAddr);
    bool sendTo(const std::string& addr, const std::vector<uint8_t>& pkt);
    bool sendRaw(const std::vector<uint8_t>& pkt); // to host (client) 
    void broadcastSnapshot();

    int sock_{-1};
    std::thread thread_;
    std::atomic<bool> running_{false};
    bool host_{false};
    uint8_t myId_{0}, myTeam_{0};
    std::string myName_{"玩家"};
    std::string hostAddr_;      // client: "ip:port"
    std::string statusMsg_;
    int worldMode_{0}, gameMode_{0};
    double lastSend_{0};
    int scoreA_{0}, scoreB_{0};
    mutable std::mutex mu_;
    std::vector<LanPlayer> players_;   // host: all players incl self(id0); client: latest snapshot
    std::vector<LanEvent> pendingEvents_;
    uint8_t nextId_{1};
};
} // namespace nova
