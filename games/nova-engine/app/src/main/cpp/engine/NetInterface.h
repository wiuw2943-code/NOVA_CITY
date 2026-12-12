#pragma once
// CGTE 0.9.8: multiplayer INTERFACE STUB (no online play yet).
// The game does NOT connect to any server in this version. This header defines
// the transport interface a future server/relay plugs into:
//   INetTransport  - connect/disconnect/send/poll, transport-agnostic
//   LoopbackTransport - local-only in-memory transport (tests + local echo)
//   NetInterface   - game-facing wrapper, DISABLED by default
// To go online later: implement INetTransport over a real socket/WebSocket,
// hand it to NetInterface::setTransport(), and wire sendPlayerState()/poll()
// into Engine::step. No other game code needs to change.
#include <string>
#include <vector>
#include <queue>
#include <cstdint>
#include <memory>
namespace nova {

enum class NetMsgType : uint8_t {
    Hello = 0,      // handshake / version
    PlayerState,    // position/yaw/hp snapshot
    Fire,           // shot fired
    Hit,            // hit report
    Chat,           // text chat
    RoomJoin,       // join a room/lobby
    RoomLeave,      // leave room
    Ping            // latency probe
};

struct NetMessage {
    NetMsgType type{NetMsgType::Ping};
    uint32_t senderId{0};
    uint32_t seq{0};
    std::string payload; // small text payload (JSON-ish); future transports may binary-pack
};

struct INetTransport {
    virtual ~INetTransport() = default;
    virtual bool connect(const std::string& endpoint) = 0; // false = could not connect
    virtual void disconnect() = 0;
    virtual bool connected() const = 0;
    virtual bool send(const NetMessage& msg) = 0;          // false if not connected
    virtual std::vector<NetMessage> poll() = 0;            // drain received messages
    virtual const char* name() const = 0;
};

// Local-only transport: messages sent go into a peer's inbox (or its own when
// unlinked, for echo tests). Opens NO sockets and uses NO network.
class LoopbackTransport : public INetTransport {
public:
    bool connect(const std::string& endpoint) override;    // "loopback" only
    void disconnect() override;
    bool connected() const override { return connected_; }
    bool send(const NetMessage& msg) override;
    std::vector<NetMessage> poll() override;
    const char* name() const override { return "loopback"; }
    // Test helper: cross-link two loopbacks so a.send() -> b.poll().
    static void linkPair(LoopbackTransport& a, LoopbackTransport& b);
private:
    bool connected_{false};
    std::queue<NetMessage> inbox_;
    LoopbackTransport* peer_{nullptr};
};

// Game-facing wrapper. Disabled by default: send/poll are no-ops until a real
// transport is installed AND enabled. UI shows "联机（接口预留，暂未开放）".
class NetInterface {
public:
    NetInterface();
    void setTransport(std::shared_ptr<INetTransport> t);
    void setEnabled(bool on) { enabled_ = on; }
    bool enabled() const { return enabled_; }
    bool connected() const { return enabled_ && transport_ && transport_->connected(); }
    const char* transportName() const { return transport_ ? transport_->name() : "none"; }
    bool connect(const std::string& endpoint);
    void disconnect();
    bool sendPlayerState(float x, float z, float yaw, int hp);
    std::vector<NetMessage> poll();
private:
    bool enabled_{false};
    uint32_t seq_{0};
    std::shared_ptr<INetTransport> transport_;
};
}
