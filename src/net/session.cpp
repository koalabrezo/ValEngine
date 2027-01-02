#include "net/session.h"
#include <winsock2.h>
#include <ws2tcpip.h>
#include <algorithm>
#include <cstring>
#include <utility>

namespace net {
namespace {

constexpr double kStateInterval = 1.0 / 128;  // as often as the movement changes
constexpr double kCrowdInterval = 1.0 / 64;   // with many guests, to spare the connection of the host
constexpr size_t kCrowd = 5;                  // guests
constexpr double kPingInterval = .5;
constexpr double kMatchStateInterval = 1.0;
constexpr uint8_t kHostId = 1;
constexpr double kPeerTimeout = 45.0;
constexpr double kConnectTimeout = 6.0;
constexpr double kJoinRetryInterval = 0.5;

// Windows reports on the next read that an earlier packet found nobody, which would hide the packets behind it.
void prepare(SOCKET s) {
    u_long nonblock = 1;
    ioctlsocket(s, FIONBIO, &nonblock);
    BOOL report = FALSE;
    DWORD unused = 0;
    constexpr DWORD kConnectionReset = _WSAIOW(IOC_VENDOR, 12);  // SIO_UDP_CONNRESET
    WSAIoctl(s, kConnectionReset, &report, sizeof report, nullptr, 0, &unused, nullptr, nullptr);
    const int room = 1 << 18;
    setsockopt(s, SOL_SOCKET, SO_RCVBUF, reinterpret_cast<const char*>(&room), sizeof room);
}

SOCKET toSock(uintptr_t s) { return static_cast<SOCKET>(s); }

sockaddr_in toSockAddr(uint32_t ipNet, uint16_t portNet) {
    sockaddr_in sa{};
    sa.sin_family = AF_INET;
    sa.sin_addr.s_addr = ipNet;
    sa.sin_port = portNet;
    return sa;
}

uint32_t ipToNet(const std::array<uint8_t, 4>& ip) {
    uint32_t v = 0;
    std::memcpy(&v, ip.data(), 4);
    return v;
}

}  // namespace

Session::Session() = default;

Session::~Session() {
    leave("closed");
    if (wsaReady_) WSACleanup();
}

bool Session::ensureWsa() {
    if (wsaReady_) return true;
    WSADATA wd{};
    wsaReady_ = WSAStartup(MAKEWORD(2, 2), &wd) == 0;
    return wsaReady_;
}

void Session::closeSocket() {
    if (toSock(sock_) != INVALID_SOCKET) {
        closesocket(toSock(sock_));
        sock_ = static_cast<uintptr_t>(INVALID_SOCKET);
    }
}

void Session::sendTo(const PeerAddr& addr, const std::vector<uint8_t>& bytes) {
    if (toSock(sock_) == INVALID_SOCKET || bytes.empty()) return;
    const sockaddr_in sa = toSockAddr(addr.ipNet, addr.portNet);
    sendto(toSock(sock_), reinterpret_cast<const char*>(bytes.data()), int(bytes.size()), 0,
           reinterpret_cast<const sockaddr*>(&sa), sizeof sa);
}

void Session::broadcast(const std::vector<uint8_t>& bytes, uint8_t exceptId) {
    for (const auto& [id, peer] : peers_)
        if (id != exceptId) sendTo(peer.addr, bytes);
}

void Session::tell(const std::vector<uint8_t>& bytes, uint8_t exceptId) {
    if (mode_ == Mode::Joined) {
        if (const auto host = peers_.find(kHostId); host != peers_.end()) host->second.link.send(bytes);
        return;
    }
    for (auto& [id, peer] : peers_)
        if (id != exceptId) peer.link.send(bytes);
}

void Session::introduce() {
    if (active()) tell(writePlayerInfo({localId_, localName_, localAgent_}));
}

void Session::flush(double now) {
    for (auto& [id, peer] : peers_) {
        if (mode_ != Mode::Hosting && id != kHostId) continue;
        for (auto& frame : peer.link.due(now, peer.roundTrip)) sendTo(peer.addr, writeReliable({frame.seq, std::move(frame.bytes)}));
        if (!std::exchange(peer.owesAck, false)) continue;
        const auto ack = peer.link.ack();
        sendTo(peer.addr, writeAck({ack.next, ack.later}));
    }
}

uint32_t Session::stampOf(double now) const { return uint32_t(uint64_t(std::max(0., now - epoch_) / kStampUnit)); }

void Session::heardPong(Peer& peer, uint32_t stamp, double now) {
    const double took = (stampOf(now) - stamp) * kStampUnit;
    if (took < 0 || took > 5) return;
    peer.roundTrip = peer.info.pingMs ? peer.roundTrip + (took - peer.roundTrip) * .25 : took;
    peer.info.pingMs = std::max(1, int(peer.roundTrip * 1000 + .5));
}

bool Session::openLink(Peer& peer, const uint8_t* data, size_t len, std::vector<std::vector<uint8_t>>& inside) {
    if (AckPkt a; readAck(data, len, a)) {
        peer.link.confirmed({a.next, a.later});
        return true;
    }
    ReliablePkt p;
    if (!readReliable(data, len, p)) return false;
    peer.owesAck = true;
    inside = peer.link.receive(p.seq, std::move(p.inner));
    return true;
}

uint8_t Session::findPeerByAddr(const PeerAddr& addr) const {
    for (const auto& [id, peer] : peers_)
        if (peer.addr == addr) return id;
    return 0;
}

uint8_t Session::allocateId() const {
    for (uint8_t id = 2; id <= kMaxPlayers; id++)
        if (!peers_.count(id)) return id;
    return 0;
}

void Session::pushNotice(const std::string& text) {
    events_.push_back({RoomEvent::Kind::Notice, "", text, {}});
}

void Session::pushError(const std::string& text) {
    events_.push_back({RoomEvent::Kind::Error, "", text, {}});
}

bool Session::host(uint16_t port, const std::string& map, const std::string& playerName, const std::string& agent, std::string& error, Access access) {
    leave("restarting");
    if (!ensureWsa()) {
        error = "Winsock initialization failed";
        return false;
    }

    SOCKET s = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (s == INVALID_SOCKET) {
        error = "could not create UDP socket";
        return false;
    }

    prepare(s);

    sockaddr_in bindAddr{};
    bindAddr.sin_family = AF_INET;
    bindAddr.sin_addr.s_addr = access == Access::Loopback ? htonl(INADDR_LOOPBACK) : INADDR_ANY;
    bindAddr.sin_port = htons(port);
    if (bind(s, reinterpret_cast<const sockaddr*>(&bindAddr), sizeof bindAddr) != 0) {
        closesocket(s);
        error = "UDP port " + std::to_string(port) + " is already in use";
        return false;
    }

    sock_ = static_cast<uintptr_t>(s);
    mode_ = Mode::Hosting;
    localId_ = 1;
    port_ = port;
    seq_ = 0;
    epoch_ = -1;
    lastNow_ = -1;
    matchStart_ = -1;
    syncedMatchSeconds_ = 0;
    matchSyncedAt_ = -1;
    lastMatchSent_ = 0;
    roomFlags_ = 0;
    localScore_ = {localId_, 0, 0, 0, 0};
    if (!playerName.empty()) localName_ = playerName.substr(0, kMaxNameLen);
    if (!agent.empty()) localAgent_ = agent.substr(0, kMaxNameLen);
    if (!map.empty()) currentMap_ = map.substr(0, kMaxMapLen);
    peers_.clear();
    netInfo_ = {};
    if (access != Access::Loopback) {
        if (const auto lan = localLanIpv4()) netInfo_.lan = Endpoint{*lan, port};
    }
    if (access == Access::Router) {
        netFuture_ = std::async(std::launch::async, [port] { return discoverAndForward(port); });
        netInfo_.note = "Checking router. Wait for the Internet code before sharing.";
    } else {
        netFuture_ = {};
        netInfo_.note = "LAN or VPN. On VPN share your VPN IPv4 and port.";
    }
    pushNotice("Private room started on UDP " + std::to_string(port) + " | LAN code: " + lanCode());
    return true;
}

bool Session::join(const std::string& target, const std::string& playerName, const std::string& agent, std::string& error) {
    const auto ep = parseRoomTarget(target, &error);
    if (!ep) return false;

    leave("switching room");
    if (!ensureWsa()) {
        error = "Winsock initialization failed";
        return false;
    }

    SOCKET s = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (s == INVALID_SOCKET) {
        error = "could not create UDP socket";
        return false;
    }
    prepare(s);

    sockaddr_in any{};
    any.sin_family = AF_INET;
    any.sin_addr.s_addr = INADDR_ANY;
    any.sin_port = 0;
    bind(s, reinterpret_cast<const sockaddr*>(&any), sizeof any);

    sock_ = static_cast<uintptr_t>(s);
    mode_ = Mode::Connecting;
    localId_ = 0;
    port_ = ep->port;
    seq_ = 0;
    epoch_ = -1;
    lastNow_ = -1;
    matchStart_ = -1;
    syncedMatchSeconds_ = 0;
    matchSyncedAt_ = -1;
    lastMatchSent_ = 0;
    roomFlags_ = 0;
    localScore_ = {};
    joinedEndpoint_ = *ep;
    hostAddr_ = {ipToNet(ep->ip), htons(ep->port)};
    if (!playerName.empty()) localName_ = playerName.substr(0, kMaxNameLen);
    if (!agent.empty()) localAgent_ = agent.substr(0, kMaxNameLen);
    peers_.clear();
    connectStarted_ = 0;
    lastJoinTry_ = -99;
    lastHostHeard_ = 0;

    pushNotice("Connecting to room " + encodeRoomCode(*ep) + " (" + ep->toString() + ")...");
    return true;
}

void Session::leave(const std::string& reason) {
    if (mode_ == Mode::Offline) return;
    if (mode_ == Mode::Hosting) {
        for (int i = 0; i < 3; i++) broadcast(writeLeave({localId_, "host closed the room"}));  // there is nobody left to repeat it
    } else if (mode_ == Mode::Joined) {
        for (int i = 0; i < 3; i++) sendTo(hostAddr_, writeLeave({localId_, reason}));
    }
    closeSocket();
    peers_.clear();
    mode_ = Mode::Offline;
    localId_ = 0;
    localScore_ = {};
    roomFlags_ = 0;
    matchStart_ = -1;
    syncedMatchSeconds_ = 0;
    matchSyncedAt_ = -1;
}

void Session::setName(const std::string& name) {
    if (name.empty() || name.substr(0, kMaxNameLen) == localName_) return;
    localName_ = name.substr(0, kMaxNameLen);
    introduce();
}

void Session::setAgent(const std::string& agent) {
    if (agent.empty() || agent.substr(0, kMaxNameLen) == localAgent_) return;
    localAgent_ = agent.substr(0, kMaxNameLen);
    introduce();
}

void Session::setMap(const std::string& map) {
    if (map.empty() || map == currentMap_) return;
    currentMap_ = map.substr(0, kMaxMapLen);
    if (mode_ == Mode::Hosting) {
        localScore_ = {localId_, 0, 0, 0, 0};
        for (auto& [id, peer] : peers_) {
            peer.info.kills = peer.info.deaths = 0;
            peer.info.streak = 0;
        }
        matchStart_ = lastNow_ >= 0 ? lastNow_ : -1;
        tell(writeMapChange({currentMap_}));
        tell(writeMatchState(buildMatchState(lastNow_ >= 0 ? lastNow_ : 0)));
        events_.push_back({RoomEvent::Kind::MatchState, "", "", {}});
    }
}

void Session::sendChat(const std::string& text) {
    if (!active() || text.empty()) return;
    const ChatMsgPkt pkt{localId_, localName_, text.substr(0, kMaxChatLen)};
    tell(writeChatMsg(pkt));
    if (mode_ == Mode::Hosting) {
        events_.push_back({RoomEvent::Kind::Chat, pkt.sender, pkt.text, {}});
    }
}

void Session::sendShot(const ShotEventPkt& shot) {
    if (!active()) return;
    ShotEventPkt p = shot;
    p.shooterId = localId_;
    tell(writeShotEvent(p));
}

void Session::sendAbility(AbilityPkt ability) {
    if (!active()) return;
    ability.playerId = localId_;
    tell(writeAbility(ability));
}

void Session::sendFlying(FlyingPkt flying) {
    if (!active()) return;
    flying.playerId = localId_;
    if (mode_ == Mode::Hosting) broadcast(writeFlying(flying));
    else sendTo(hostAddr_, writeFlying(flying));
}

MatchStatePkt Session::buildMatchState(double now) const {
    MatchStatePkt m{};
    m.matchSeconds = uint32_t(std::max(0.0, matchStart_ >= 0 && now >= matchStart_ ? now - matchStart_ : 0.0));
    m.flags = roomFlags_;
    m.players.push_back({localId_, localScore_.kills, localScore_.deaths, 0, localScore_.streak});
    for (const auto& [id, peer] : peers_) {
        if (m.players.size() >= kMaxPlayers) break;
        const uint16_t ping = uint16_t(std::clamp(peer.info.pingMs, 0, 65535));
        m.players.push_back({id, peer.info.kills, peer.info.deaths, ping, peer.info.streak});
    }
    return m;
}

void Session::recordKill(KillEventPkt kill, double now) {
    if (kill.victimId == localId_) {
        localScore_.deaths++;
        localScore_.streak = 0;
    } else if (const auto v = peers_.find(kill.victimId); v != peers_.end()) {
        v->second.info.deaths++;
        v->second.info.streak = 0;
    } else return;

    uint8_t streak = 0;
    if (kill.killerId != 0 && kill.killerId != kill.victimId) {
        if (kill.killerId == localId_) {
            localScore_.kills++;
            if (localScore_.streak < 255) localScore_.streak++;
            streak = localScore_.streak;
        } else if (const auto k = peers_.find(kill.killerId); k != peers_.end()) {
            k->second.info.kills++;
            if (k->second.info.streak < 255) k->second.info.streak++;
            streak = k->second.info.streak;
        } else {
            kill.killerId = 0;
        }
    }
    kill.killerStreak = streak;
    // Send updated MatchState before KillEvent in the same reliable stream so guests read up-to-date scores on Kill.
    tell(writeMatchState(buildMatchState(now)));
    tell(writeKillEvent(kill));
    RoomEvent ev{RoomEvent::Kind::Kill, "", "", {}};
    ev.kill = kill;
    events_.push_back(std::move(ev));
}

void Session::sendKill(KillEventPkt kill) {
    if (!active()) return;
    kill.victimId = localId_;
    if (mode_ == Mode::Hosting) {
        if (kill.killerId != 0 && kill.killerId != localId_ && !peers_.count(kill.killerId)) kill.killerId = 0;
        recordKill(kill, lastNow_ >= 0 ? lastNow_ : 0);
    } else {
        tell(writeKillEvent(kill));
    }
}

void Session::resetScores() {
    if (mode_ != Mode::Hosting) return;
    localScore_ = {localId_, 0, 0, 0, 0};
    for (auto& [id, peer] : peers_) {
        peer.info.kills = peer.info.deaths = 0;
        peer.info.streak = 0;
    }
    matchStart_ = lastNow_ >= 0 ? lastNow_ : -1;
    tell(writeMatchState(buildMatchState(lastNow_ >= 0 ? lastNow_ : 0)));
    tell(writeChatMsg({0, "Room", "Scores reset"}));
    pushNotice("Scores reset");
    events_.push_back({RoomEvent::Kind::MatchState, "", "", {}});
}

void Session::setWallVision(bool on) {
    if (mode_ != Mode::Hosting) return;
    const uint8_t next = on ? uint8_t(roomFlags_ | kRoomWallVision) : uint8_t(roomFlags_ & ~kRoomWallVision);
    if (next == roomFlags_) return;
    roomFlags_ = next;
    tell(writeMatchState(buildMatchState(lastNow_ >= 0 ? lastNow_ : 0)));
    const std::string msg = on ? "See players through walls: ON" : "See players through walls: OFF";
    tell(writeChatMsg({0, "Room", msg}));
    pushNotice(msg);
    events_.push_back({RoomEvent::Kind::MatchState, "", "", {}});
}

PlayerScore Session::localScore() const {
    PlayerScore s = localScore_;
    s.playerId = localId_;
    s.pingMs = mode_ == Mode::Joined ? uint16_t(std::clamp(pingMs(), 0, 65535)) : 0;
    return s;
}

double Session::matchSeconds() const {
    if (mode_ == Mode::Hosting) return matchStart_ >= 0 && lastNow_ >= matchStart_ ? lastNow_ - matchStart_ : 0.0;
    if (mode_ == Mode::Joined) return matchSyncedAt_ >= 0 && lastNow_ >= matchSyncedAt_ ? syncedMatchSeconds_ + (lastNow_ - matchSyncedAt_) : syncedMatchSeconds_;
    return 0.0;
}

std::string Session::shareCode() const {
    if (mode_ == Mode::Hosting) {
        if (netInfo_.external) return encodeRoomCode(*netInfo_.external);
        if (netInfo_.lan) return encodeRoomCode(*netInfo_.lan);
        return encodeRoomCode({{127, 0, 0, 1}, port_});
    }
    if (mode_ == Mode::Joined || mode_ == Mode::Connecting) return encodeRoomCode(joinedEndpoint_);
    return {};
}

std::string Session::lanCode() const {
    if (netInfo_.lan) return encodeRoomCode(*netInfo_.lan);
    return encodeRoomCode({{127, 0, 0, 1}, port_});
}

std::vector<RemotePlayer> Session::remotePlayers() const {
    std::vector<RemotePlayer> out;
    out.reserve(peers_.size());
    for (const auto& [id, peer] : peers_) out.push_back(peer.info);
    return out;
}

std::vector<RemotePlayer> Session::remotePlayers(double now) {
    std::vector<RemotePlayer> out;
    out.reserve(peers_.size());
    for (auto& [id, peer] : peers_) {
        out.push_back(peer.info);
        out.back().hasState = peer.motion.sample(now, out.back().state);
    }
    return out;
}

int Session::pingMs() const {
    int worst = 0;
    for (const auto& [id, peer] : peers_)
        if (mode_ == Mode::Hosting || id == kHostId) worst = std::max(worst, peer.info.pingMs);
    return worst;
}

std::vector<RoomEvent> Session::takeEvents() {
    std::vector<RoomEvent> out;
    out.swap(events_);
    return out;
}

void Session::poll(double now, const PlayerStatePkt& localState) {
    if (mode_ == Mode::Offline) return;
    if (epoch_ < 0) epoch_ = now;
    lastNow_ = now;
    if (mode_ == Mode::Hosting && matchStart_ < 0) matchStart_ = now;

    // Check async UPnP/external IP discovery
    if (mode_ == Mode::Hosting && netFuture_.valid()
        && netFuture_.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
        netInfo_ = netFuture_.get();
        pushNotice("Room code: " + shareCode() + " | LAN: " + lanCode() + " (" + netInfo_.note + ")");
    }

    // Drain incoming UDP datagrams
    uint8_t buf[1400];
    for (int iter = 0; iter < 1024 && mode_ != Mode::Offline; iter++) {
        sockaddr_in from{};
        int fromLen = sizeof from;
        const int n = recvfrom(toSock(sock_), reinterpret_cast<char*>(buf), sizeof buf, 0,
                               reinterpret_cast<sockaddr*>(&from), &fromLen);
        if (n < 0) {
            if (WSAGetLastError() == WSAEWOULDBLOCK) break;
            continue;
        }
        const PeerAddr addr{from.sin_addr.s_addr, from.sin_port};
        if (mode_ == Mode::Hosting) handleHostPacket(addr, buf, size_t(n), now);
        else handleClientPacket(addr, buf, size_t(n), now);
    }

    if (mode_ == Mode::Connecting) {
        if (connectStarted_ == 0) connectStarted_ = now;
        if (now - connectStarted_ > kConnectTimeout) {
            pushError("Timed out joining room " + encodeRoomCode(joinedEndpoint_) + " (check host firewall / port forwarding / VPN, and that both have the same version)");
            leave("timeout");
            return;
        }
        if (now - lastJoinTry_ >= kJoinRetryInterval) {
            lastJoinTry_ = now;
            sendTo(hostAddr_, writeJoinRequest({localName_, localAgent_}));
        }
        return;
    }

    // Without this remainder a game at 144 fps would send 72 times per second and not 128.
    const double interval = mode_ == Mode::Hosting && peers_.size() > kCrowd ? kCrowdInterval : kStateInterval;
    if (now - lastStateSent_ >= interval - .0005) {
        lastStateSent_ = std::max(lastStateSent_ + interval, now - interval);
        PlayerStatePkt s = localState;
        s.playerId = localId_;
        s.seq = ++seq_;
        s.stamp = stampOf(now);
        const auto bytes = writePlayerState(s);
        if (mode_ == Mode::Hosting) broadcast(bytes);
        else sendTo(hostAddr_, bytes);
    }

    // Periodic ping / keepalive
    if (now - lastPingSent_ >= kPingInterval) {
        lastPingSent_ = now;
        const PingPkt ping{stampOf(now)};
        if (mode_ == Mode::Hosting) broadcast(writePing(PacketType::Ping, ping));
        else sendTo(hostAddr_, writePing(PacketType::Ping, ping));
    }

    // Periodic match state sync (live pings and shared clock)
    if (mode_ == Mode::Hosting && !peers_.empty() && now - lastMatchSent_ >= kMatchStateInterval) {
        lastMatchSent_ = now;
        broadcast(writeMatchState(buildMatchState(now)));
    }

    // Timeout checks
    if (mode_ == Mode::Hosting) {
        bool removed = false;
        for (auto it = peers_.begin(); it != peers_.end();) {
            if (now - it->second.info.lastHeard > kPeerTimeout) {
                const uint8_t gone = it->first;
                const std::string name = it->second.info.name;
                it = peers_.erase(it);
                tell(writeLeave({gone, "timed out"}));
                pushNotice(name + " timed out");
                removed = true;
            } else {
                ++it;
            }
        }
        if (removed) tell(writeMatchState(buildMatchState(now)));
    } else if (mode_ == Mode::Joined && lastHostHeard_ > 0 && now - lastHostHeard_ > kPeerTimeout) {
        pushError("Lost connection to room host");
        leave("host timeout");
        return;
    }
    flush(now);
}

void Session::handleHostPacket(const PeerAddr& from, const uint8_t* data, size_t len, double now) {
    if (const uint8_t theirs = otherVersion(data, len); theirs && len >= 4 && data[3] == uint8_t(PacketType::JoinRequest)) {
        auto answer = writeLeave({0, "the host has another version of the game: install the same one"});
        answer[2] = theirs;  // or they would not read it
        sendTo(from, answer);
        return;
    }
    PacketHeader hdr;
    if (!parseHeader(data, len, hdr)) return;

    if (hdr.type == PacketType::JoinRequest) {
        JoinRequestPkt req;
        if (!readJoinRequest(data, len, req)) return;
        uint8_t id = findPeerByAddr(from);
        if (id == 0) {
            id = allocateId();
            if (id == 0) {
                sendTo(from, writeLeave({0, "room is full"}));
                return;
            }
            Peer& p = peers_[id];
            p.addr = from;
            p.info.id = id;
            p.info.name = req.name.empty() ? ("Player " + std::to_string(id)) : req.name;
            p.info.agent = req.agent.empty() ? "Wushu" : req.agent;
            pushNotice(p.info.name + " joined the room");
            tell(writePlayerInfo({id, p.info.name, p.info.agent}), id);
            tell(writeChatMsg({0, "Room", p.info.name + " joined"}), id);
            p.link.send(writePlayerInfo({localId_, localName_, localAgent_}));
            for (const auto& [other, peer] : peers_)
                if (other != id) p.link.send(writePlayerInfo({other, peer.info.name, peer.info.agent}));
            tell(writeMatchState(buildMatchState(now)));
        }
        peers_[id].info.lastHeard = now;
        sendTo(from, writeJoinAccept({id, currentMap_, localName_}));
        return;
    }

    const uint8_t senderId = findPeerByAddr(from);
    if (senderId == 0) return;
    Peer& peer = peers_[senderId];
    peer.info.lastHeard = now;
    std::vector<std::vector<uint8_t>> inside;
    if (!openLink(peer, data, len, inside)) return readAsHost(senderId, data, len, now);
    for (const auto& p : inside) {
        if (!peers_.count(senderId)) return;  // one of them said goodbye
        readAsHost(senderId, p.data(), p.size(), now);
    }
}

void Session::readAsHost(uint8_t senderId, const uint8_t* data, size_t len, double now) {
    PacketHeader hdr;
    if (!parseHeader(data, len, hdr)) return;
    Peer& peer = peers_[senderId];
    switch (hdr.type) {
        case PacketType::Leave: {
            const std::string name = peer.info.name;
            peers_.erase(senderId);
            tell(writeLeave({senderId, "left"}));
            tell(writeMatchState(buildMatchState(now)));
            pushNotice(name + " left the room");
            break;
        }
        case PacketType::Ping:
            if (PingPkt p; readPing(data, len, p)) sendTo(peer.addr, writePing(PacketType::Pong, p));
            break;
        case PacketType::Pong:
            if (PingPkt p; readPing(data, len, p)) heardPong(peer, p.stamp, now);
            break;
        case PacketType::PlayerInfo: {
            PlayerInfoPkt p;
            if (!readPlayerInfo(data, len, p)) break;
            if (!p.name.empty()) peer.info.name = p.name;
            if (!p.agent.empty()) peer.info.agent = p.agent;
            tell(writePlayerInfo({senderId, peer.info.name, peer.info.agent}), senderId);
            break;
        }
        case PacketType::PlayerState: {
            PlayerStatePkt s;
            if (!readPlayerState(data, len, s)) break;
            s.playerId = senderId;
            peer.motion.push(s, now);
            peer.info.state = *peer.motion.newest();
            peer.info.hasState = true;
            broadcast(writePlayerState(s), senderId);
            break;
        }
        case PacketType::Ability: {
            AbilityPkt a;
            if (!readAbility(data, len, a)) break;
            a.playerId = senderId;
            tell(writeAbility(a), senderId);
            RoomEvent e{RoomEvent::Kind::Ability, "", "", {}};
            e.ability = std::move(a);
            events_.push_back(std::move(e));
            break;
        }
        case PacketType::Flying: {
            FlyingPkt a;
            if (!readFlying(data, len, a)) break;
            a.playerId = senderId;
            broadcast(writeFlying(a), senderId);
            RoomEvent e{RoomEvent::Kind::Flying, "", "", {}};
            e.flying = a;
            events_.push_back(std::move(e));
            break;
        }
        case PacketType::ShotEvent: {
            ShotEventPkt s;
            if (!readShotEvent(data, len, s)) break;
            s.shooterId = senderId;
            tell(writeShotEvent(s), senderId);
            events_.push_back({RoomEvent::Kind::Shot, peer.info.name, "", s});
            break;
        }
        case PacketType::KillEvent: {
            KillEventPkt k;
            if (!readKillEvent(data, len, k)) break;
            k.victimId = senderId;
            if (k.killerId != 0 && k.killerId != localId_ && !peers_.count(k.killerId)) k.killerId = 0;
            recordKill(k, now);
            break;
        }
        case PacketType::ChatMsg: {
            ChatMsgPkt m;
            if (!readChatMsg(data, len, m)) break;
            m.senderId = senderId;
            m.sender = peer.info.name;
            tell(writeChatMsg(m));
            events_.push_back({RoomEvent::Kind::Chat, m.sender, m.text, {}});
            break;
        }
        default: break;
    }
}

void Session::handleClientPacket(const PeerAddr& from, const uint8_t* data, size_t len, double now) {
    if (!(from == hostAddr_)) return;
    PacketHeader hdr;
    if (!parseHeader(data, len, hdr)) return;
    lastHostHeard_ = now;

    if (mode_ == Mode::Connecting) {
        // What overtakes the welcome is not confirmed, so the host sends it again.
        if (LeavePkt no; readLeave(data, len, no)) {
            pushError("Could not join: " + no.reason);
            leave("refused");
            return;
        }
        JoinAcceptPkt yes;
        if (!readJoinAccept(data, len, yes) || yes.playerId <= kHostId || yes.playerId > kMaxPlayers) return;
        localId_ = yes.playerId;
        mode_ = Mode::Joined;
        currentMap_ = yes.map;
        Peer& host = peers_[kHostId];
        host.addr = hostAddr_;
        host.info.id = kHostId;
        host.info.name = yes.hostName;
        pushNotice("Joined " + yes.hostName + "'s room on " + yes.map);
        events_.push_back({RoomEvent::Kind::MapChange, yes.hostName, yes.map, {}});
        introduce();  // the name or the agent may have changed while it asked
        return;
    }

    const auto host = peers_.find(kHostId);
    if (host == peers_.end()) return;
    std::vector<std::vector<uint8_t>> inside;
    if (!openLink(host->second, data, len, inside)) return readAsGuest(data, len, now);
    for (const auto& p : inside) {
        if (mode_ != Mode::Joined) return;
        readAsGuest(p.data(), p.size(), now);
    }
}

void Session::readAsGuest(const uint8_t* data, size_t len, double now) {
    PacketHeader hdr;
    if (!parseHeader(data, len, hdr)) return;
    switch (hdr.type) {
        case PacketType::Leave: {
            LeavePkt lv;
            if (!readLeave(data, len, lv)) break;
            if (lv.playerId <= kHostId || lv.playerId == localId_) {
                pushNotice("Disconnected: " + lv.reason);
                leave("host left");
            } else if (const auto it = peers_.find(lv.playerId); it != peers_.end()) {
                pushNotice(it->second.info.name + " left the room");
                peers_.erase(it);
            }
            break;
        }
        case PacketType::Ping:
            if (PingPkt p; readPing(data, len, p)) sendTo(hostAddr_, writePing(PacketType::Pong, p));
            break;
        case PacketType::Pong:
            if (PingPkt p; readPing(data, len, p)) heardPong(peers_[kHostId], p.stamp, now);
            break;
        case PacketType::PlayerInfo: {
            PlayerInfoPkt p;
            if (!readPlayerInfo(data, len, p) || p.playerId == 0 || p.playerId > kMaxPlayers || p.playerId == localId_) break;
            RemotePlayer& who = peers_[p.playerId].info;
            who.id = p.playerId;
            who.name = p.name;
            who.agent = p.agent;
            break;
        }
        case PacketType::PlayerState: {
            PlayerStatePkt s;
            if (!readPlayerState(data, len, s)) break;
            const auto it = peers_.find(s.playerId);  // one that left, or was not introduced yet, does not appear
            if (it == peers_.end()) break;
            Peer& p = it->second;
            p.motion.push(s, now);
            p.info.state = *p.motion.newest();
            p.info.hasState = true;
            p.info.lastHeard = now;
            break;
        }
        case PacketType::Ability: {
            AbilityPkt a;
            if (!readAbility(data, len, a) || !peers_.count(a.playerId)) break;
            RoomEvent e{RoomEvent::Kind::Ability, "", "", {}};
            e.ability = std::move(a);
            events_.push_back(std::move(e));
            break;
        }
        case PacketType::Flying: {
            FlyingPkt a;
            if (!readFlying(data, len, a) || !peers_.count(a.playerId)) break;
            RoomEvent e{RoomEvent::Kind::Flying, "", "", {}};
            e.flying = a;
            events_.push_back(std::move(e));
            break;
        }
        case PacketType::ShotEvent: {
            ShotEventPkt s;
            if (!readShotEvent(data, len, s) || s.shooterId == localId_) break;
            const auto it = peers_.find(s.shooterId);
            events_.push_back({RoomEvent::Kind::Shot, it != peers_.end() ? it->second.info.name : "Player", "", s});
            break;
        }
        case PacketType::KillEvent: {
            KillEventPkt k;
            if (!readKillEvent(data, len, k)) break;
            RoomEvent e{RoomEvent::Kind::Kill, "", "", {}};
            e.kill = k;
            events_.push_back(std::move(e));
            break;
        }
        case PacketType::MatchState: {
            MatchStatePkt m;
            if (!readMatchState(data, len, m)) break;
            syncedMatchSeconds_ = double(m.matchSeconds);
            matchSyncedAt_ = now;
            roomFlags_ = m.flags;
            for (const PlayerScore& ps : m.players) {
                if (ps.playerId == localId_) {
                    localScore_.kills = ps.kills;
                    localScore_.deaths = ps.deaths;
                    localScore_.streak = ps.streak;
                } else if (const auto it = peers_.find(ps.playerId); it != peers_.end()) {
                    it->second.info.kills = ps.kills;
                    it->second.info.deaths = ps.deaths;
                    it->second.info.streak = ps.streak;
                    // Keep our measured RTT to the host intact; other guests' pings come from the host.
                    if (ps.playerId != kHostId) it->second.info.pingMs = ps.pingMs;
                }
            }
            events_.push_back({RoomEvent::Kind::MatchState, "", "", {}});
            break;
        }
        case PacketType::ChatMsg: {
            ChatMsgPkt m;
            if (!readChatMsg(data, len, m)) break;
            events_.push_back({RoomEvent::Kind::Chat, m.sender, m.text, {}});
            break;
        }
        case PacketType::MapChange: {
            MapChangePkt mc;
            if (!readMapChange(data, len, mc) || mc.map.empty()) break;
            currentMap_ = mc.map;
            events_.push_back({RoomEvent::Kind::MapChange, "", mc.map, {}});
            break;
        }
        default: break;
    }
}

}  // namespace net
