// CGTE 0.9.9 LAN multiplayer implementation (UDP, host-relayed).
// See LanNet.h for the wire protocol. Sockets are POSIX (works on Android
// NDK and on the Linux host for tests). All failures are soft: a broken
// network never crashes single-player.
#include "LanNet.h"
#include <cstring>
#include <cstdio>
#include <algorithm>
#include <unistd.h>
#include <arpa/inet.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <ifaddrs.h>
#include <fcntl.h>
#include <errno.h>
namespace nova {

static void putU8(std::vector<uint8_t>& v, uint8_t x) { v.push_back(x); }
static void putU16(std::vector<uint8_t>& v, uint16_t x) { v.push_back(x & 0xFF); v.push_back((x >> 8) & 0xFF); }
static void putI16(std::vector<uint8_t>& v, int16_t x) { putU16(v, (uint16_t)x); }
static void putF32(std::vector<uint8_t>& v, float f) { uint32_t u; std::memcpy(&u, &f, 4); for (int i = 0; i < 4; i++) v.push_back((u >> (8 * i)) & 0xFF); }
static void putStr(std::vector<uint8_t>& v, const std::string& s, size_t fixed) {
    for (size_t i = 0; i < fixed; i++) v.push_back(i < s.size() ? (uint8_t)s[i] : 0);
}
static bool getU8(const uint8_t* d, size_t n, size_t& o, uint8_t& x) { if (o + 1 > n) return false; x = d[o++]; return true; }
static bool getU16(const uint8_t* d, size_t n, size_t& o, uint16_t& x) { if (o + 2 > n) return false; x = d[o] | (d[o + 1] << 8); o += 2; return true; }
static bool getI16(const uint8_t* d, size_t n, size_t& o, int16_t& x) { uint16_t u; if (!getU16(d, n, o, u)) return false; x = (int16_t)u; return true; }
static bool getF32(const uint8_t* d, size_t n, size_t& o, float& f) { if (o + 4 > n) return false; uint32_t u = 0; for (int i = 0; i < 4; i++) u |= ((uint32_t)d[o + i]) << (8 * i); o += 4; std::memcpy(&f, &u, 4); return true; }
static bool getStr(const uint8_t* d, size_t n, size_t& o, size_t fixed, std::string& s) {
    if (o + fixed > n) return false;
    s.clear(); for (size_t i = 0; i < fixed; i++) { if (d[o + i]) s.push_back((char)d[o + i]); else break; }
    o += fixed; return true;
}
static std::vector<uint8_t> header(uint8_t type) { return {'C', 'G', LAN_PROTO_VER, type}; }
static std::string addrStr(const sockaddr_in& a) {
    char buf[64]; std::snprintf(buf, sizeof(buf), "%s:%d", inet_ntoa(a.sin_addr), ntohs(a.sin_port)); return buf;
}
static bool parseAddr(const std::string& s, sockaddr_in& a) {
    size_t c = s.rfind(':'); if (c == std::string::npos) return false;
    std::memset(&a, 0, sizeof(a)); a.sin_family = AF_INET;
    a.sin_addr.s_addr = inet_addr(s.substr(0, c).c_str());
    a.sin_port = htons((uint16_t)std::atoi(s.c_str() + c + 1));
    return a.sin_addr.s_addr != INADDR_NONE;
}
static int makeUdp(int port, bool broadcast) {
    int s = ::socket(AF_INET, SOCK_DGRAM, 0); if (s < 0) return -1;
    int yes = 1; setsockopt(s, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes));
    if (broadcast) setsockopt(s, SOL_SOCKET, SO_BROADCAST, &yes, sizeof(yes));
    sockaddr_in a{}; a.sin_family = AF_INET; a.sin_addr.s_addr = INADDR_ANY; a.sin_port = htons((uint16_t)port);
    if (::bind(s, (sockaddr*)&a, sizeof(a)) < 0) { ::close(s); return -1; }
    int fl = fcntl(s, F_GETFL, 0); fcntl(s, F_SETFL, fl | O_NONBLOCK);
    return s;
}

bool LanSession::checkHeader(const uint8_t* d, size_t n, uint8_t& type) {
    if (n < 4 || d[0] != 'C' || d[1] != 'G' || d[2] != LAN_PROTO_VER) return false;
    type = d[3]; return true;
}
std::vector<uint8_t> LanSession::encodePlayer(const LanPlayer& p) {
    std::vector<uint8_t> v;
    putU8(v, p.id); putU8(v, p.team); putStr(v, p.name, 16);
    putF32(v, p.x); putF32(v, p.y); putF32(v, p.z); putF32(v, p.yaw); putF32(v, p.pitch);
    putU8(v, p.stance); putU8(v, p.weapon); putI16(v, p.hp); putU8(v, p.dead ? 1 : 0);
    return v;
}
bool LanSession::decodePlayer(const uint8_t* d, size_t n, size_t& o, LanPlayer& p) {
    uint8_t dead;
    if (!getU8(d, n, o, p.id) || !getU8(d, n, o, p.team) || !getStr(d, n, o, 16, p.name)) return false;
    if (!getF32(d, n, o, p.x) || !getF32(d, n, o, p.y) || !getF32(d, n, o, p.z) ||
        !getF32(d, n, o, p.yaw) || !getF32(d, n, o, p.pitch)) return false;
    if (!getU8(d, n, o, p.stance) || !getU8(d, n, o, p.weapon) || !getI16(d, n, o, p.hp) || !getU8(d, n, o, dead)) return false;
    p.dead = dead != 0; return true;
}
std::vector<uint8_t> LanSession::encodeEvent(const LanEvent& e) {
    std::vector<uint8_t> v = header(7);
    putU8(v, e.kind); putU8(v, e.from); putU8(v, e.to); putI16(v, e.dmg); return v;
}
bool LanSession::decodeEvent(const uint8_t* d, size_t n, LanEvent& e) {
    uint8_t t; if (!checkHeader(d, n, t) || t != 7) return false;
    size_t o = 4; return getU8(d, n, o, e.kind) && getU8(d, n, o, e.from) && getU8(d, n, o, e.to) && getI16(d, n, o, e.dmg);
}

std::string LanSession::localIp() {
    ifaddrs* ifa = nullptr; std::string out;
    if (getifaddrs(&ifa) == 0) {
        for (ifaddrs* p = ifa; p; p = p->ifa_next) {
            if (!p->ifa_addr || p->ifa_addr->sa_family != AF_INET) continue;
            std::string ip = inet_ntoa(((sockaddr_in*)p->ifa_addr)->sin_addr);
            if (ip.rfind("127.", 0) != 0) { out = ip; break; }
        }
        freeifaddrs(ifa);
    }
    return out;
}

bool LanSession::startHost(const std::string& name, int worldMode, int gameMode, std::string& err) {
    stop();
    sock_ = makeUdp(LAN_GAME_PORT, true);
    if (sock_ < 0) { err = "端口被占用，无法创建房间"; statusMsg_ = err; return false; }
    host_ = true; myId_ = 0; myTeam_ = 0; myName_ = name; worldMode_ = worldMode; gameMode_ = gameMode;
    scoreA_ = scoreB_ = 0; nextId_ = 1;
    { std::lock_guard<std::mutex> lk(mu_); players_.clear(); LanPlayer me; me.id = 0; me.team = 0; me.name = name; players_.push_back(me); }
    running_ = true; thread_ = std::thread(&LanSession::netThread, this);
    statusMsg_ = "房间已创建，等待玩家加入（本机IP " + localIp() + "，端口 " + std::to_string(LAN_GAME_PORT) + "）";
    return true;
}

bool LanSession::join(const std::string& ip, const std::string& name, std::string& err) {
    stop();
    sock_ = makeUdp(0, true);
    if (sock_ < 0) { err = "无法打开网络"; statusMsg_ = err; return false; }
    host_ = false; myName_ = name; hostAddr_ = ip + ":" + std::to_string(LAN_GAME_PORT);
    auto pkt = header(3); putU16(pkt, LAN_BUILD_VER); putStr(pkt, name, 24);
    // send JOIN, wait for ACK (up to 2s, retry 3x)
    for (int attempt = 0; attempt < 3; attempt++) {
        sendTo(hostAddr_, pkt);
        for (int i = 0; i < 20; i++) {
            uint8_t buf[2048]; sockaddr_in from{}; socklen_t fl = sizeof(from);
            int r = (int)::recvfrom(sock_, buf, sizeof(buf), 0, (sockaddr*)&from, &fl);
            if (r > 0) {
                uint8_t t; if (checkHeader(buf, r, t) && t == 4 && r >= 7) {
                    uint8_t id = buf[4], team = buf[5], reason = buf[6];
                    if (id == 0xFF) {
                        err = reason == 1 ? "版本不一致，请双方更新到同一版本" : "房间已满";
                        statusMsg_ = err; stop(); return false;
                    }
                    myId_ = id; myTeam_ = team;
                    { std::lock_guard<std::mutex> lk(mu_); players_.clear(); }
                    running_ = true; thread_ = std::thread(&LanSession::netThread, this);
                    statusMsg_ = "已加入房间（" + std::string(team == 0 ? "A队" : "B队") + "）";
                    return true;
                }
            }
            usleep(30000);
        }
    }
    err = "找不到房间：请确认双方在同一WiFi、房主已创建房间";
    statusMsg_ = err; stop(); return false;
}

void LanSession::stop() {
    if (running_ && sock_ >= 0) {
        auto pkt = header(8); putU8(pkt, myId_);
        if (host_) { std::lock_guard<std::mutex> lk(mu_); for (auto& p : players_) if (p.id != 0 && !p.addr.empty()) sendTo(p.addr, pkt); }
        else sendTo(hostAddr_, pkt);
    }
    running_ = false;
    if (thread_.joinable()) thread_.join();
    if (sock_ >= 0) { ::close(sock_); sock_ = -1; }
    std::lock_guard<std::mutex> lk(mu_); players_.clear(); pendingEvents_.clear();
}

std::string LanSession::status() const { return statusMsg_; }

bool LanSession::sendTo(const std::string& addr, const std::vector<uint8_t>& pkt) {
    sockaddr_in a; if (sock_ < 0 || !parseAddr(addr, a)) return false;
    return ::sendto(sock_, pkt.data(), pkt.size(), 0, (sockaddr*)&a, sizeof(a)) >= 0;
}
bool LanSession::sendRaw(const std::vector<uint8_t>& pkt) { return sendTo(hostAddr_, pkt); }

void LanSession::netThread() {
    uint8_t buf[2048];
    while (running_) {
        sockaddr_in from{}; socklen_t fl = sizeof(from);
        int r = (int)::recvfrom(sock_, buf, sizeof(buf), 0, (sockaddr*)&from, &fl);
        if (r > 0) handlePacket(buf, (size_t)r, addrStr(from));
        else usleep(2000);
    }
}

void LanSession::handlePacket(const uint8_t* d, size_t n, const std::string& fromAddr) {
    uint8_t t; if (!checkHeader(d, n, t)) return;
    if (host_) {
        if (t == 1) { // DISCOVER -> ANNOUNCE reply
            auto pkt = header(2); putStr(pkt, myName_, 24);
            std::lock_guard<std::mutex> lk(mu_);
            putU8(pkt, (uint8_t)players_.size()); putU8(pkt, (uint8_t)worldMode_); putU8(pkt, (uint8_t)gameMode_);
            sendTo(fromAddr, pkt); return;
        }
        if (t == 3 && n >= 30) { // JOIN
            size_t o = 4; uint16_t ver; std::string name;
            if (!getU16(d, n, o, ver) || !getStr(d, n, o, 24, name)) return;
            auto ack = header(4);
            std::lock_guard<std::mutex> lk(mu_);
            // re-join from same addr: reuse id
            for (auto& p : players_) if (p.addr == fromAddr) { putU8(ack, p.id); putU8(ack, p.team); putU8(ack, 0); sendTo(fromAddr, ack); return; }
            if (ver != LAN_BUILD_VER) { putU8(ack, 0xFF); putU8(ack, 0); putU8(ack, 1); sendTo(fromAddr, ack); return; }
            if ((int)players_.size() >= LAN_MAX_PLAYERS) { putU8(ack, 0xFF); putU8(ack, 0); putU8(ack, 2); sendTo(fromAddr, ack); return; }
            LanPlayer p; p.id = nextId_++; p.team = (uint8_t)((players_.size() % 2)); p.name = name.empty() ? "玩家" : name; p.addr = fromAddr;
            players_.push_back(p);
            putU8(ack, p.id); putU8(ack, p.team); putU8(ack, 0); sendTo(fromAddr, ack);
            statusMsg_ = "房间中：" + std::to_string(players_.size()) + " 人";
            return;
        }
        if (t == 5 && n >= 34) { // STATE from client
            size_t o = 4; LanPlayer s;
            if (!getU8(d, n, o, s.id) || !getF32(d, n, o, s.x) || !getF32(d, n, o, s.y) || !getF32(d, n, o, s.z) ||
                !getF32(d, n, o, s.yaw) || !getF32(d, n, o, s.pitch) || !getU8(d, n, o, s.stance) ||
                !getU8(d, n, o, s.weapon) || !getI16(d, n, o, s.hp) || o >= n) return;
            s.dead = d[o] != 0;
            std::lock_guard<std::mutex> lk(mu_);
            for (auto& p : players_) if (p.id == s.id && p.addr == fromAddr) {
                p.x = s.x; p.y = s.y; p.z = s.z; p.yaw = s.yaw; p.pitch = s.pitch;
                p.stance = s.stance; p.weapon = s.weapon; p.dead = s.dead; p.lastSeen = 0; // tick() stamps time via age counter below
                // hp is host-owned: only accept client's own hp when it went UP (respawn heal)
                if (s.hp > p.hp) p.hp = s.hp;
            }
            return;
        }
        if (t == 7) { // EVENT: host applies hits, relays fire/death
            LanEvent e; if (!decodeEvent(d, n, e)) return;
            std::lock_guard<std::mutex> lk(mu_);
            if (e.kind == 2) { // hit: host owns hp/score
                for (auto& p : players_) if (p.id == e.to && !p.dead) {
                    p.hp -= e.dmg;
                    if (p.hp <= 0) {
                        p.hp = 0; p.dead = true;
                        uint8_t shooterTeam = 0; for (auto& q : players_) if (q.id == e.from) shooterTeam = q.team;
                        if (shooterTeam == 0) scoreA_++; else scoreB_++;
                        LanEvent de; de.kind = 3; de.from = e.from; de.to = e.to; de.dmg = 0;
                        auto dp = encodeEvent(de);
                        for (auto& q : players_) if (q.id != 0 && !q.addr.empty()) sendTo(q.addr, dp);
                        pendingEvents_.push_back(de);
                    }
                }
            }
            pendingEvents_.push_back(e);
            // relay the hit to all clients so the victim mirrors hp/death
            { auto hp2 = encodeEvent(e); for (auto& q : players_) if (q.id != 0 && !q.addr.empty()) sendTo(q.addr, hp2); }
            return;
        }
        if (t == 8) { // LEAVE
            std::lock_guard<std::mutex> lk(mu_);
            players_.erase(std::remove_if(players_.begin(), players_.end(),
                [&](const LanPlayer& p) { return p.addr == fromAddr; }), players_.end());
            statusMsg_ = "房间中：" + std::to_string(players_.size()) + " 人";
            return;
        }
    } else {
        if (t == 6) { // SNAPSHOT
            size_t o = 4; uint16_t sa, sb; uint8_t cnt;
            if (!getU16(d, n, o, sa) || !getU16(d, n, o, sb) || !getU8(d, n, o, cnt)) return;
            std::vector<LanPlayer> ps;
            for (int i = 0; i < cnt; i++) { LanPlayer p; if (!decodePlayer(d, n, o, p)) return; ps.push_back(p); }
            std::lock_guard<std::mutex> lk(mu_);
            players_ = ps; scoreA_ = sa; scoreB_ = sb;
            return;
        }
        if (t == 7) { LanEvent e; if (decodeEvent(d, n, e)) { std::lock_guard<std::mutex> lk(mu_); pendingEvents_.push_back(e); } return; }
        if (t == 8) { statusMsg_ = "房主已离开，联机结束"; running_ = false; return; }
    }
}

void LanSession::broadcastSnapshot() {
    std::vector<LanPlayer> ps; std::vector<std::string> addrs;
    { std::lock_guard<std::mutex> lk(mu_); ps = players_; for (auto& p : ps) if (p.id != 0) addrs.push_back(p.addr); }
    auto pkt = header(6);
    putU16(pkt, (uint16_t)scoreA_); putU16(pkt, (uint16_t)scoreB_); putU8(pkt, (uint8_t)ps.size());
    for (auto& p : ps) { auto e = encodePlayer(p); pkt.insert(pkt.end(), e.begin(), e.end()); }
    for (auto& a : addrs) if (!a.empty()) sendTo(a, pkt);
}

void LanSession::tick(double nowSec, const LanPlayer& local, std::vector<LanEvent>& outEvents) {
    if (!running_) return;
    { std::lock_guard<std::mutex> lk(mu_); outEvents.swap(pendingEvents_); }
    if (nowSec - lastSend_ < 1.0 / 15.0) return;
    lastSend_ = nowSec;
    if (host_) {
        { std::lock_guard<std::mutex> lk(mu_);
          for (auto& p : players_) if (p.id == 0) { p.x = local.x; p.y = local.y; p.z = local.z; p.yaw = local.yaw; p.pitch = local.pitch; p.stance = local.stance; p.weapon = local.weapon; p.dead = local.dead; if (local.hp > p.hp) p.hp = local.hp; }
          // timeout: clients silent >5s are dropped (age via lastSeen accumulation in tick count)
          for (auto& p : players_) if (p.id != 0) p.lastSeen += 1.0 / 15.0;
          players_.erase(std::remove_if(players_.begin(), players_.end(),
              [](const LanPlayer& p) { return p.id != 0 && p.lastSeen > 5.0; }), players_.end());
        }
        broadcastSnapshot();
    } else {
        auto pkt = header(5);
        putU8(pkt, myId_); putF32(pkt, local.x); putF32(pkt, local.y); putF32(pkt, local.z);
        putF32(pkt, local.yaw); putF32(pkt, local.pitch); putU8(pkt, local.stance); putU8(pkt, local.weapon);
        putI16(pkt, local.hp); putU8(pkt, local.dead ? 1 : 0);
        sendRaw(pkt);
    }
}

void LanSession::sendEvent(const LanEvent& ev) {
    if (!running_) return;
    if (host_) {
        // host's own event goes through the same host logic
        auto pkt = encodeEvent(ev);
        handlePacket(pkt.data(), pkt.size(), "self");
        // relay fire events to clients so they can show muzzle flash
        if (ev.kind == 1) { std::lock_guard<std::mutex> lk(mu_); for (auto& p : players_) if (p.id != 0 && !p.addr.empty()) sendTo(p.addr, pkt); }
    } else sendRaw(encodeEvent(ev));
}

std::vector<LanPlayer> LanSession::remotes() const {
    std::lock_guard<std::mutex> lk(mu_);
    std::vector<LanPlayer> out;
    for (auto& p : players_) if (p.id != myId_) out.push_back(p);
    return out;
}

std::vector<LanHostInfo> LanSession::discover(int waitMs) {
    std::vector<LanHostInfo> out;
    int s = makeUdp(0, true); if (s < 0) return out;
    // hosts answer DISCOVER on the game port? No: discovery uses its own
    // broadcast port; hosts must listen there too. To keep one socket, hosts
    // also bind the discover port in startHost via a second socket thread —
    // here we simply broadcast to BOTH ports and accept ANNOUNCE replies.
    auto pkt = header(1);
    sockaddr_in bc{}; bc.sin_family = AF_INET; bc.sin_addr.s_addr = INADDR_BROADCAST;
    bc.sin_port = htons(LAN_DISCOVER_PORT);
    ::sendto(s, pkt.data(), pkt.size(), 0, (sockaddr*)&bc, sizeof(bc));
    bc.sin_port = htons(LAN_GAME_PORT);
    ::sendto(s, pkt.data(), pkt.size(), 0, (sockaddr*)&bc, sizeof(bc));
    // also try subnet broadcast of local ip
    std::string lip = localIp();
    if (!lip.empty()) {
        size_t dot = lip.rfind('.');
        if (dot != std::string::npos) {
            sockaddr_in sb{}; sb.sin_family = AF_INET;
            sb.sin_addr.s_addr = inet_addr((lip.substr(0, dot) + ".255").c_str());
            sb.sin_port = htons(LAN_GAME_PORT);
            ::sendto(s, pkt.data(), pkt.size(), 0, (sockaddr*)&sb, sizeof(sb));
        }
    }
    int waited = 0;
    while (waited < waitMs) {
        uint8_t buf[512]; sockaddr_in from{}; socklen_t fl = sizeof(from);
        int r = (int)::recvfrom(s, buf, sizeof(buf), 0, (sockaddr*)&from, &fl);
        if (r > 0) {
            uint8_t t; size_t o = 4; std::string name; uint8_t pl, wm, gm;
            if (checkHeader(buf, r, t) && t == 2 && getStr(buf, r, o, 24, name) &&
                getU8(buf, r, o, pl) && getU8(buf, r, o, wm) && getU8(buf, r, o, gm)) {
                LanHostInfo h; h.name = name; h.ip = inet_ntoa(from.sin_addr); h.players = pl; h.worldMode = wm; h.gameMode = gm;
                bool dup = false; for (auto& x : out) if (x.ip == h.ip) dup = true;
                if (!dup) out.push_back(h);
            }
        } else { usleep(10000); waited += 10; }
    }
    ::close(s);
    return out;
}
} // namespace nova
