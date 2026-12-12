#include "NetInterface.h"
#include <cstdio>
namespace nova {

bool LoopbackTransport::connect(const std::string& endpoint) {
    // Local-only: only the literal "loopback" endpoint is accepted. Any real
    // address is refused so this stub can never silently go online.
    if (endpoint != "loopback") return false;
    connected_ = true;
    return true;
}
void LoopbackTransport::disconnect() { connected_ = false; }
bool LoopbackTransport::send(const NetMessage& msg) {
    if (!connected_) return false;
    if (peer_) peer_->inbox_.push(msg); else inbox_.push(msg);
    return true;
}
std::vector<NetMessage> LoopbackTransport::poll() {
    std::vector<NetMessage> out;
    while (!inbox_.empty()) { out.push_back(inbox_.front()); inbox_.pop(); }
    return out;
}
void LoopbackTransport::linkPair(LoopbackTransport& a, LoopbackTransport& b) {
    a.peer_ = &b; b.peer_ = &a;
}

NetInterface::NetInterface() : transport_(std::make_shared<LoopbackTransport>()) {}
void NetInterface::setTransport(std::shared_ptr<INetTransport> t) { transport_ = std::move(t); }
bool NetInterface::connect(const std::string& endpoint) {
    if (!enabled_ || !transport_) return false;
    return transport_->connect(endpoint);
}
void NetInterface::disconnect() { if (transport_) transport_->disconnect(); }
bool NetInterface::sendPlayerState(float x, float z, float yaw, int hp) {
    if (!connected()) return false;
    char buf[128];
    std::snprintf(buf, sizeof(buf), "{\"x\":%.2f,\"z\":%.2f,\"yaw\":%.3f,\"hp\":%d}", x, z, yaw, hp);
    NetMessage m; m.type = NetMsgType::PlayerState; m.seq = ++seq_; m.payload = buf;
    return transport_->send(m);
}
std::vector<NetMessage> NetInterface::poll() {
    if (!connected()) return {};
    return transport_->poll();
}
}
