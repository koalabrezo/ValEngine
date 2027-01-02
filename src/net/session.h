// Non-blocking UDP listen-server and client session for ValEngine private rooms.
// Owned by Program so connections survive map transitions.
#pragma once
#include "net/motion_buffer.h"
#include "net/protocol.h"
#include "net/reliable.h"
#include "net/room_code.h"
#include "net/upnp.h"
#include <cstdint>
#include <future>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace net {

enum class Mode { Offline, Hosting, Connecting, Joined };

struct RemotePlayer {
    uint8_t id = 0;
    std::string name;
    std::string agent;
    PlayerStatePkt state;  // the last one that arrived, or in remotePlayers the one to show now
    double lastHeard = 0;
    int pingMs = 0;
    uint16_t kills = 0;
    uint16_t deaths = 0;
    uint8_t streak = 0;
    bool hasState = false;
};

struct RoomEvent {
    enum class Kind { Notice, Error, Chat, MapChange, Shot, Ability, Flying, Kill, MatchState };
    Kind kind = Kind::Notice;
    std::string sender;
    std::string text;
    ShotEventPkt shot;
    AbilityPkt ability{};
    FlyingPkt flying{};
    KillEventPkt kill{};
};

enum class Access { Local, Router, Loopback };

class Session {
public:
    Session();
    ~Session();
    Session(const Session&) = delete;
    Session& operator=(const Session&) = delete;

    bool host(uint16_t port, const std::string& map, const std::string& playerName, const std::string& agent, std::string& error, Access access = Access::Local);
    bool join(const std::string& target, const std::string& playerName, const std::string& agent, std::string& error);
    void leave(const std::string& reason = "left");

    void setName(const std::string& name);
    void setAgent(const std::string& agent);
    void setMap(const std::string& map);
    void sendChat(const std::string& text);
    void sendShot(const ShotEventPkt& shot);
    void sendAbility(AbilityPkt ability);
    void sendFlying(FlyingPkt flying);  // many times per second: one that is lost is not repeated
    void sendKill(KillEventPkt kill);   // victim notifies room of an authoritative elimination
    void resetScores();                 // host only: clears kills, deaths, streaks and match clock
    void setWallVision(bool on);        // host only: allow or hide nameplates through walls

    // Call once per frame with current wall-clock time (seconds) and local player snapshot.
    void poll(double now, const PlayerStatePkt& localState);

    Mode mode() const { return mode_; }
    bool active() const { return mode_ == Mode::Hosting || mode_ == Mode::Joined; }
    bool connecting() const { return mode_ == Mode::Connecting; }
    uint8_t localId() const { return localId_; }
    uint16_t hostPort() const { return port_; }
    const std::string& localName() const { return localName_; }
    const std::string& currentMap() const { return currentMap_; }
    std::string shareCode() const;  // external code if known, else LAN/localhost code
    std::string lanCode() const;
    std::string networkNote() const { return netInfo_.note; }

    std::vector<RemotePlayer> remotePlayers(double now);  // where each one is seen at that time
    std::vector<RemotePlayer> remotePlayers() const;  // who is there
    PlayerScore localScore() const;
    double matchSeconds() const;
    bool wallVision() const { return (roomFlags_ & kRoomWallVision) != 0; }
    int pingMs() const;  // to the host, or the worst of the guests
    size_t playerCount() const { return active() ? peers_.size() + 1 : 0; }
    std::vector<RoomEvent> takeEvents();

private:
    struct PeerAddr {
        uint32_t ipNet = 0;  // network byte order
        uint16_t portNet = 0;
        bool operator==(const PeerAddr&) const = default;
        bool operator<(const PeerAddr& o) const {
            return ipNet != o.ipNet ? ipNet < o.ipNet : portNet < o.portNet;
        }
    };

    struct Peer {
        RemotePlayer info;
        PeerAddr addr;
        MotionBuffer motion;
        ReliableChannel link;  // only between the host and each guest
        double roundTrip = .1;
        bool owesAck = false;
    };

    bool ensureWsa();
    void closeSocket();
    void sendTo(const PeerAddr& addr, const std::vector<uint8_t>& bytes);
    void broadcast(const std::vector<uint8_t>& bytes, uint8_t exceptId = 0);
    void tell(const std::vector<uint8_t>& bytes, uint8_t exceptId = 0);  // the same, but it always arrives
    void introduce();  // says who we are, after a change
    void flush(double now);  // what has to be sent again, and what has to be confirmed
    uint32_t stampOf(double now) const;
    void heardPong(Peer& peer, uint32_t stamp, double now);
    bool openLink(Peer& peer, const uint8_t* data, size_t len, std::vector<std::vector<uint8_t>>& inside);  // true: it was of the link
    void readAsHost(uint8_t senderId, const uint8_t* data, size_t len, double now);
    void readAsGuest(const uint8_t* data, size_t len, double now);
    uint8_t findPeerByAddr(const PeerAddr& addr) const;
    uint8_t allocateId() const;
    void handleHostPacket(const PeerAddr& from, const uint8_t* data, size_t len, double now);
    void handleClientPacket(const PeerAddr& from, const uint8_t* data, size_t len, double now);
    MatchStatePkt buildMatchState(double now) const;
    void recordKill(KillEventPkt kill, double now);
    void pushNotice(const std::string& text);
    void pushError(const std::string& text);

    bool wsaReady_ = false;
    uintptr_t sock_ = ~uintptr_t(0);  // INVALID_SOCKET without exposing winsock2.h in header
    Mode mode_ = Mode::Offline;
    uint8_t localId_ = 0;
    uint16_t port_ = kDefaultPort;
    uint32_t seq_ = 0;
    double epoch_ = -1;  // what the stamps count from
    double lastNow_ = -1;
    double matchStart_ = -1;        // host clock when the match started or reset
    double syncedMatchSeconds_ = 0; // guest: last received matchSeconds
    double matchSyncedAt_ = -1;     // guest: local clock when syncedMatchSeconds_ arrived
    double lastMatchSent_ = 0;
    uint8_t roomFlags_ = 0;
    PlayerScore localScore_{};
    std::string localName_ = "Player";
    std::string localAgent_ = "Wushu";
    std::string currentMap_ = "Ascent";

    PeerAddr hostAddr_{};
    Endpoint joinedEndpoint_{};
    double connectStarted_ = 0;
    double lastJoinTry_ = 0;
    double lastStateSent_ = 0;
    double lastPingSent_ = 0;
    double lastHostHeard_ = 0;

    std::map<uint8_t, Peer> peers_;
    std::vector<RoomEvent> events_;
    NetworkInfo netInfo_;
    std::future<NetworkInfo> netFuture_;
};

}  // namespace net
