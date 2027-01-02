// The server, without the sockets: packets come in with the address they came from, and go out the same way. Everything that comes is taken
// for a lie until it is proved: nothing is kept for an address that did not answer, and no answer to a stranger is longer than the question.
#pragma once
#include "net/stage.h"
#include "net/wire.h"
#include <deque>
#include <functional>
#include <map>
#include <memory>
#include <optional>

struct Address {
    std::array<uint8_t, 16> ip{};  // an IPv4 one as ::ffff:a.b.c.d
    uint16_t port = 0;
    auto operator<=>(const Address&) const = default;
};

struct HostSettings {
    std::string name = "ValEngine", password;
    RoomSettings room;
    int updates = 64;  // per second
    int mostKbps = 512;  // to each person
    int mostPing = 0;  // milliseconds; 0: any
    int perAddress = 4;  // people from the same address: friends in the same house
    int watchers = 2;  // who may watch without playing, besides the places of the match
    float watchDelay = 0;  // seconds: what they see is this old, so that they can tell nobody where the others are
    float silent = 10;  // seconds until who says nothing is out
    unsigned seed = 1;
    std::vector<std::string> modes{std::begin(kRoomModes), std::end(kRoomModes)};  // the ones people may vote for
    bool portuguese = false;  // what the server says in the chat
};

class Host {
public:
    using Send = std::function<void(const Address&, ByteView)>;
    Host(HostSettings settings, std::shared_ptr<const Stage> first, Send send);
    void got(const Address& from, ByteView packet, double now);  // now: seconds, always forward
    void step(double now);  // one step of the match
    void close();  // tells everybody that it is over
    void arm(const std::map<std::string, WeaponStats>& stats);
    Room& room() { return *room_; }
    std::function<std::shared_ptr<const Stage>()> next;  // the map after this one; null: it is not ready yet
    std::vector<std::string> maps;  // the ones next may give, for who votes
    std::function<void(const std::string& map)> pick;  // the one next has to give
    const Stage& stage() const { return *stage_; }
    std::shared_ptr<const Stage> shared() const { return stage_; }
    int people() const;  // who plays
    int watchers() const { return int(guests_.size()) - people(); }
    bool isEmpty() const { return guests_.empty(); }
    struct Counts { uint64_t in = 0, out = 0, refused = 0, bytesIn = 0, bytesOut = 0; } counts;
    std::function<void(const std::string&)> log;  // for whoever runs it; no addresses in it
private:
    struct Bucket {
        float has = 0;
        double at = 0;
        bool take(double now, float each, float most, float cost = 1);
    };
    struct Guest {
        uint32_t id = 0;
        Address at;
        wire::Nonce nonce{};
        wire::Keys keys;
        wire::Window window;
        int place = -1;
        bool watches = false;
        std::string name, asked;  // asked: as it was written, before two of them were told apart
        uint32_t sent = 0;
        double heard = 0, joined = 0, late = 0, mayCall = 0;  // mayCall: a vote
        float ping = 0;
        uint16_t chatted = 0;  // number of the last line of chat that came
        Bucket packets, chats, bytes;
        bool open = false;  // something closed with its key came: it knows the key
        struct Waiting { uint16_t number; std::vector<uint8_t> bytes; };
        std::deque<Waiting> events;  // until it says they came
        uint16_t lastEvent = 0;
        std::array<double, Room::kMostPlaces> sawAt{};
    };
    struct Vote {
        enum Kind { Kick, Map, Mode, Skip, Restart, BotsAre } kind = Kick;
        uint32_t by = 0, target = 0;  // ids
        int rank = 0;  // of the bots; -1: none
        std::string map, mode, en, pt;
        std::map<uint32_t, bool> said;
        double until = 0;
        bool opened = false, news = false;
    };
    struct Out { std::array<uint8_t, 16> ip; std::string name; double until; };  // only in memory; with no name, whoever comes from there
    bool command(Guest& g, const std::string& said, double now);  // false: it is only talk
    void votes(double now);
    bool isOut(const Address& a, const std::string& name, double now);
    static std::array<uint8_t, 16> home(const Address& a);  // the address, or the half of it that is of one house
    bool mayAsk(const Address& from, uint32_t type, double now);
    void notice(Guest& g, const char* en, const char* pt);
    void noticeAll(const std::string& en, const std::string& pt);
    void answer(const Address& to, PacketWriter w);
    void refuse(const Address& to, const wire::Nonce& nonce, wire::No why);
    void hello(const Address& from, PacketReader& r, double now);
    void join(const Address& from, PacketReader& r, double now);
    void info(const Address& from, PacketReader& r, size_t size);
    void data(Guest& g, ByteView packet, double now);
    wire::Nonce cookieOf(const Address& a, const wire::Nonce& nonce, uint32_t minute) const;
    void tell(Guest& g, const wire::Event& e);
    void tellAll(const wire::Event& e);
    void snapshot(Guest& g, double now, bool lines);
    void send(Guest& g, const wire::Snapshot& s, double now);
    wire::Snapshot seen(double now, bool lines) const;  // by who watches: everything
    void fill(wire::Snapshot& s, double now, bool lines, int except) const;
    void showLate(double now);
    bool votes(const Guest& g) const { return !g.watches || people() == 0; }  // who watches only decides when nobody plays
    bool shows(Guest& g, size_t other, double now);
    bool sees(Guest& g, size_t who, size_t other, double now);
    void drop(size_t which, wire::No why, const std::string& how);
    void whoIs(Guest& to, int place);
    void begin(std::shared_ptr<const Stage> stage);
    void tellRules(Guest* only);
    bool mayRetake() const;
    void gather();

    HostSettings settings_;
    std::shared_ptr<const Stage> stage_;
    Send send_;
    std::unique_ptr<Room> room_;
    std::map<std::string, WeaponStats> stats_;
    std::vector<std::unique_ptr<Guest>> guests_;
    std::array<uint8_t, 32> secret_{};
    std::map<std::array<uint8_t, 16>, Bucket> strangers_;
    Bucket asks_, hellos_, joins_, home_;  // of everybody together; home_: this machine, which asks how it is
    std::optional<Vote> vote_;
    std::vector<Out> out_;
    bool going_ = false;  // to another map, as soon as it is ready
    double mayVote_ = 0, tipAt_ = 0;
    unsigned tip_ = 0;
    double swept_ = 0, now_ = 0;
    uint32_t steps_ = 0;
    std::deque<std::pair<uint32_t, wire::Shot>> shots_;  // the step each one is of
    uint16_t shotsMade_ = 0;
    std::deque<std::pair<double, wire::Snapshot>> late_;  // for who watches with a delay, and when each one was
    std::deque<std::pair<double, wire::Event>> lateEvents_;
};
