// Binary UDP packet protocol for ValEngine private rooms.
// Pure rules (no socket dependency) so serialization is fully unit-tested.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace net {

inline constexpr uint16_t kPacketMagic = 0x5645u;  // "VE"
inline constexpr uint8_t kProtocolVersion = 2;
inline constexpr uint8_t kMaxPlayers = 10;
inline constexpr size_t kMaxNameLen = 20;
inline constexpr size_t kMaxMapLen = 32;
inline constexpr size_t kMaxEventLen = 24;
inline constexpr size_t kMaxChatLen = 200;
inline constexpr double kStampUnit = 1e-4;  // seconds, of every time that travels

enum class PacketType : uint8_t {
    JoinRequest = 1,
    JoinAccept  = 2,
    Leave       = 3,
    Ping        = 4,
    Pong        = 5,
    PlayerState = 6,
    ShotEvent   = 7,
    ChatMsg     = 8,
    MapChange   = 9,
    PlayerInfo  = 10,  // who a player is: only when it changes
    Reliable    = 11,  // carries another packet that must arrive
    Ack         = 12,
    Ability     = 13,  // something an ability did
    Flying      = 14,  // where what an ability threw is now
    KillEvent   = 15,  // authoritative elimination broadcast to the room
    MatchState  = 16,  // shared scoreboard, streaks, pings and match clock
};

struct JoinRequestPkt {
    std::string name;
    std::string agent;
};

struct JoinAcceptPkt {
    uint8_t playerId = 0;
    std::string map;
    std::string hostName;
};

struct LeavePkt {
    uint8_t playerId = 0;
    std::string reason;
};

struct PingPkt {
    uint32_t stamp = 0;  // of the clock of who asked
};

struct PlayerStatePkt {
    uint8_t playerId = 0;
    uint32_t seq = 0;
    uint32_t stamp = 0;  // when it was true, by the clock of who sends it
    float px = 0, py = 0, pz = 0;
    float vx = 0, vy = 0, vz = 0;
    float yaw = 0, pitch = 0, height = 180;
    uint8_t flags = 0;  // bit0=onGround, bit1=crouched, bit2=alive, bit3=shooting, bit4=zoomed, bit5=knife
    uint8_t life = 100;
    uint8_t gun = 13;   // BotGun::Vandal
    uint8_t knives = 0;  // of an ability, in front of the hands
};

struct PlayerInfoPkt {
    uint8_t playerId = 0;
    std::string name;
    std::string agent;
};

inline constexpr uint8_t kFlagGround   = 1u << 0;
inline constexpr uint8_t kFlagCrouched = 1u << 1;
inline constexpr uint8_t kFlagAlive    = 1u << 2;
inline constexpr uint8_t kFlagShooting = 1u << 3;
inline constexpr uint8_t kFlagZoomed   = 1u << 4;
inline constexpr uint8_t kFlagKnife    = 1u << 5;

struct ShotEventPkt {
    uint8_t shooterId = 0;
    uint8_t targetId = 0;   // 0 if miss / world hit
    uint8_t gun = 13;
    uint8_t region = 1;     // 0=Head, 1=Body, 2=Leg
    uint8_t wall = 0;
    float damage = 0;
    float fx = 0, fy = 0, fz = 0;
    float dx = 0, dy = 0, dz = 0;
};

struct ChatMsgPkt {
    uint8_t senderId = 0;
    std::string sender;
    std::string text;
};

struct MapChangePkt {
    std::string map;
};

// An event of the kit of a player, by its name. "knife": one thrown, to x y z.
struct AbilityPkt {
    uint8_t playerId = 0;
    std::string name;
    uint32_t thing = 0;  // which of the ones thrown
    float x = 0, y = 0, z = 0, strength = 1;
};

struct FlyingPkt {
    uint8_t playerId = 0;
    uint32_t thing = 0;
    float x = 0, y = 0, z = 0, vx = 0, vy = 0, vz = 0;
};

// What is not a weapon of the list, in ShotEventPkt::gun and KillEventPkt::gun.
inline constexpr uint8_t kFallHit = 253, kKnifeHit = 254, kAbilityHit = 255;

inline constexpr uint8_t kKillHead = 1u << 0;
inline constexpr uint8_t kKillWall = 1u << 1;

struct KillEventPkt {
    uint8_t killerId = 0;      // 0: environment (fall)
    uint8_t victimId = 0;
    uint8_t gun = 13;          // BotGun, kKnifeHit, kAbilityHit, or kFallHit
    uint8_t flags = 0;         // kKillHead | kKillWall
    uint8_t killerStreak = 0;  // killer's streak in the current life
};

struct PlayerScore {
    uint8_t playerId = 0;
    uint16_t kills = 0;
    uint16_t deaths = 0;
    uint16_t pingMs = 0;
    uint8_t streak = 0;
};

inline constexpr uint8_t kRoomWallVision = 1u << 0;  // off by default: players hidden behind walls

struct MatchStatePkt {
    uint32_t matchSeconds = 0;
    uint8_t flags = 0;  // kRoomWallVision
    std::vector<PlayerScore> players;
};

struct ReliablePkt {
    uint32_t seq = 0;
    std::vector<uint8_t> inner;  // a whole packet
};

struct AckPkt {
    uint32_t next = 0, later = 0;  // as in ReliableChannel::Ack
};

struct PacketHeader {
    PacketType type{};
    size_t payloadOffset = 0;
};

bool parseHeader(const uint8_t* data, size_t len, PacketHeader& out);

std::vector<uint8_t> writeJoinRequest(const JoinRequestPkt& p);
bool readJoinRequest(const uint8_t* data, size_t len, JoinRequestPkt& out);

std::vector<uint8_t> writeJoinAccept(const JoinAcceptPkt& p);
bool readJoinAccept(const uint8_t* data, size_t len, JoinAcceptPkt& out);

std::vector<uint8_t> writeLeave(const LeavePkt& p);
bool readLeave(const uint8_t* data, size_t len, LeavePkt& out);

std::vector<uint8_t> writePing(PacketType kind, const PingPkt& p);
bool readPing(const uint8_t* data, size_t len, PingPkt& out);

std::vector<uint8_t> writePlayerState(const PlayerStatePkt& p);
bool readPlayerState(const uint8_t* data, size_t len, PlayerStatePkt& out);

std::vector<uint8_t> writeShotEvent(const ShotEventPkt& p);
bool readShotEvent(const uint8_t* data, size_t len, ShotEventPkt& out);

std::vector<uint8_t> writeChatMsg(const ChatMsgPkt& p);
bool readChatMsg(const uint8_t* data, size_t len, ChatMsgPkt& out);

std::vector<uint8_t> writePlayerInfo(const PlayerInfoPkt& p);
bool readPlayerInfo(const uint8_t* data, size_t len, PlayerInfoPkt& out);

std::vector<uint8_t> writeAbility(const AbilityPkt& p);
bool readAbility(const uint8_t* data, size_t len, AbilityPkt& out);

std::vector<uint8_t> writeFlying(const FlyingPkt& p);
bool readFlying(const uint8_t* data, size_t len, FlyingPkt& out);

std::vector<uint8_t> writeKillEvent(const KillEventPkt& p);
bool readKillEvent(const uint8_t* data, size_t len, KillEventPkt& out);

std::vector<uint8_t> writeMatchState(const MatchStatePkt& p);
bool readMatchState(const uint8_t* data, size_t len, MatchStatePkt& out);

std::vector<uint8_t> writeReliable(const ReliablePkt& p);
bool readReliable(const uint8_t* data, size_t len, ReliablePkt& out);

std::vector<uint8_t> writeAck(const AckPkt& p);
bool readAck(const uint8_t* data, size_t len, AckPkt& out);

// A whole packet of a room, but of another version of the game: which one. 0: it is not that.
uint8_t otherVersion(const uint8_t* data, size_t len);

std::vector<uint8_t> writeMapChange(const MapChangePkt& p);
bool readMapChange(const uint8_t* data, size_t len, MapChangePkt& out);

}  // namespace net
