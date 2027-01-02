#include "net/host.h"
#include "game/modes/ranks.h"
#include <algorithm>
#include <cmath>

using namespace wire;

namespace {
    constexpr uint32_t kCookieSteps = 8;  // seconds of each step of the time in a cookie; one is good for this one and the one before
    constexpr size_t kMostEvents = 256, kEventBytes = 420, kMostName = 20, kMostChat = 120;
    constexpr uint32_t kShotSteps = 12;  // a shot goes again in the packets of these steps: one of them may be lost

    ByteView view(const Nonce& n) { return n; }

    bool isHere(const Address& a) {
        constexpr std::array<uint8_t, 16> kOne{0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1};
        return a.ip == kOne || (std::all_of(a.ip.begin(), a.ip.begin() + 10, [](uint8_t v) { return v == 0; }) && a.ip[10] == 0xff && a.ip[11] == 0xff && a.ip[12] == 127);
    }
}

// Who has one address of IPv6 has all the ones with the same first half.
std::array<uint8_t, 16> Host::home(const Address& a) {
    auto ip = a.ip;
    const bool four = std::all_of(ip.begin(), ip.begin() + 10, [](uint8_t v) { return v == 0; }) && ip[10] == 0xff && ip[11] == 0xff;
    if (!four) std::fill(ip.begin() + 8, ip.end(), uint8_t(0));
    return ip;
}

bool Host::Bucket::take(double now, float each, float most, float cost) {
    has = at == 0 ? most : std::min(most, has + float(now - at) * each);
    at = now;
    if (has < cost) return false;
    has -= cost;
    return true;
}

Host::Host(HostSettings settings, std::shared_ptr<const Stage> first, Send send)
    : settings_(std::move(settings)), send_(std::move(send)) {
    randomBytes(secret_);
    settings_.updates = std::clamp(settings_.updates, 10, 128);
    settings_.name = cleanText(settings_.name, 48);
    settings_.watchers = std::clamp(settings_.watchers, 0, kMostWatchers);
    settings_.watchDelay = std::clamp(settings_.watchDelay, 0.f, 60.f);
    settings_.room.again = false;
    begin(std::move(first));
}

void Host::arm(const std::map<std::string, WeaponStats>& stats) {
    stats_ = stats;
    room_->bots.arm(stats_);
}

int Host::people() const {
    return int(std::count_if(guests_.begin(), guests_.end(), [](const auto& g) { return !g->watches; }));
}

// On another map everybody keeps their place.
void Host::begin(std::shared_ptr<const Stage> stage) {
    room_.reset();  // it looks at the map of before
    stage_ = std::move(stage);
    const Stage& s = *stage_;
    room_ = std::make_unique<Room>(s.starts, *s.world, s.ways, settings_.room, settings_.seed++, &s.retakes);
    room_->falls = s.falls;
    if (!stats_.empty()) room_->bots.arm(stats_);
    shots_.clear();
    late_.clear();
    lateEvents_.clear();
    vote_.reset();
    going_ = false;
    for (auto& g : guests_)
        if (!g->watches) room_->sit(g->place);
    tellAll({.kind = Event::NewMap, .text = s.map});
    tellRules(nullptr);
    if (log) log("map " + s.map);
}

// What is not seen by looking.
void Host::tellRules(Guest* only) {
    const char *en = settings_.room.headshots ? "Only headshots hurt" : settings_.room.snipers ? "Only sniper rifles: Operator, Marshal and Outlaw" : settings_.room.pistols ? "Only pistols" : nullptr, *pt = settings_.room.headshots ? "S\xc3\xb3 tiro na cabe\xc3\xa7" "a machuca" : settings_.room.pistols ? "S\xc3\xb3 pistolas" : "S\xc3\xb3 snipers: Operator, Marshal e Outlaw";
    if (!en) return;
    if (only) notice(*only, en, pt);
    else noticeAll(en, pt);
}

void Host::answer(const Address& to, PacketWriter w) {
    counts.out++;
    counts.bytesOut += w.b.size();
    send_(to, w.b);
}

void Host::refuse(const Address& to, const Nonce& nonce, No why) {
    counts.refused++;
    PacketWriter w = open(Refuse);
    w.bytes(nonce);
    w.u8(uint32_t(why));
    answer(to, std::move(w));
}

Nonce Host::cookieOf(const Address& a, const Nonce& nonce, uint32_t time) const {
    PacketWriter w;
    w.bytes(a.ip);
    w.u16(a.port);
    w.u32(time);
    const Digest d = hmac(secret_, {w.b, view(nonce)});
    Nonce n;
    std::copy_n(d.begin(), n.size(), n.begin());
    return n;
}

void Host::got(const Address& from, ByteView p, double now) {
    counts.in++;
    counts.bytesIn += p.size();
    if (p.size() < 5 || p.size() > kMostBytes) return;
    PacketReader r{p};
    if (r.u32() != kMagic) return;
    const uint32_t type = r.u8();
    if (type == ToServer) {
        const uint32_t id = r.u32();
        for (auto& g : guests_)
            if (g->id == id && g->at == from) return data(*g, p, now);
        return;
    }
    if (type != Ask && type != Hello && type != Join) return;
    if (p.size() < kAsks) return;
    if (!mayAsk(from, type, now)) return;
    if (type == Ask) info(from, r, p.size());
    else if (type == Hello) hello(from, r, now);
    else join(from, r, now);
}

// Strangers have little to spend: first each one of theirs, so that a single one never spends what is of everybody, and then all of them
// together, for the match goes first. Each kind has its own: many questions do not close the door.
bool Host::mayAsk(const Address& from, uint32_t type, double now) {
    if (isHere(from)) return home_.take(now, 20, 40);
    constexpr float kEach = 10, kMost = 30;
    if (now - swept_ > 1 || now < swept_) {
        swept_ = now;
        std::erase_if(strangers_, [&](const auto& q) { return now - q.second.at > double(kMost / kEach); });  // they have all of it again
    }
    const auto house = Host::home(from);
    const auto known = strangers_.find(house);
    // with no room for more of them, somebody makes addresses up: only what is of everybody counts, or nobody new would get in
    if ((known != strangers_.end() || strangers_.size() < 4096) && !strangers_[house].take(now, kEach, kMost)) return false;
    return type == Ask ? asks_.take(now, 500, 500) : (type == Hello ? hellos_ : joins_).take(now, 2000, 2000);
}

void Host::info(const Address& from, PacketReader& r, size_t size) {
    Nonce n;
    r.bytes(n);
    PacketWriter w = open(Info);
    w.bytes(n);
    w.u16(kProtocol);
    w.text(settings_.name);
    w.text(stage().map);
    w.text(modeOf(settings_.room));
    w.u8(uint32_t(people())), w.u8(uint32_t(room_->places())), w.u8(uint32_t(room_->match().goal()));
    w.u8(uint32_t(settings_.room.bots) | uint32_t(!settings_.password.empty()) << 1);
    w.u8(uint32_t(watchers())), w.u8(uint32_t(settings_.watchers));
    if (r.good && w.b.size() <= size) answer(from, std::move(w));
}

void Host::hello(const Address& from, PacketReader& r, double now) {
    Nonce n;
    r.bytes(n);
    const uint32_t protocol = r.u16();
    if (!r.good) return;
    if (protocol != kProtocol) return refuse(from, n, No::Protocol);
    const auto time = uint32_t(now / kCookieSteps);
    PacketWriter w = open(Challenge);
    w.bytes(n);
    w.u32(time);
    w.bytes(cookieOf(from, n, time));
    w.u64(stage().files);
    w.text(stage().map);
    answer(from, std::move(w));
}

void Host::join(const Address& from, PacketReader& r, double now) {
    Nonce n, cookie, proved;
    r.bytes(n);
    const uint32_t time = r.u32(), today = uint32_t(now / kCookieSteps);
    r.bytes(cookie);
    r.bytes(proved);
    const uint64_t files = r.u64();
    std::string name = cleanText(r.text(), kMostName);
    const bool watches = r.u8() == 1;
    if (!r.good || time > today || today - time > 1 || !sameBytes(cookie, cookieOf(from, n, time))) return;
    // asked twice: the answer was lost, and it goes again with the next packets
    for (auto& g : guests_)
        if (g->at == from && g->nonce == n) return;
    if (!sameBytes(proved, proof(settings_.password, n, cookie))) return refuse(from, n, No::Password);
    if (isOut(from, name, now)) return refuse(from, n, No::Kicked);
    if (files != stage().files) return refuse(from, n, No::Files);
    // the same address and port again: the game was closed and opened
    for (size_t i = 0; i < guests_.size(); i++)
        if (guests_[i]->at == from) { drop(i, No::Closed, "came back"); break; }
    if (std::count_if(guests_.begin(), guests_.end(), [&](const auto& g) { return Host::home(g->at) == Host::home(from); }) >= settings_.perAddress) return refuse(from, n, No::Full);
    int place = -1;
    if (watches) {
        for (int k = 0; k < settings_.watchers && place < 0; k++)
            if (std::none_of(guests_.begin(), guests_.end(), [&](const auto& g) { return g->place == kFirstWatcher + k; })) place = kFirstWatcher + k;
    } else place = room_->join();
    if (place < 0) return refuse(from, n, No::Full);
    auto g = std::make_unique<Guest>();
    uint8_t id[4];
    do {
        randomBytes(id);
        g->id = uint32_t(id[0]) | uint32_t(id[1]) << 8 | uint32_t(id[2]) << 16 | uint32_t(id[3]) << 24;
    } while (std::any_of(guests_.begin(), guests_.end(), [&](const auto& o) { return o->id == g->id; }));
    g->at = from;
    g->nonce = n;
    g->keys = keys(settings_.password, n, cookie);
    g->place = place;
    g->watches = watches;
    if (name.empty()) name = "Player";
    const std::string first = name;
    g->asked = name;
    for (int k = 2; std::any_of(guests_.begin(), guests_.end(), [&](const auto& o) { return o->name == name; }); k++) name = first + " " + std::to_string(k);
    g->name = name;
    g->heard = g->joined = now;
    guests_.push_back(std::move(g));
    Guest& me = *guests_.back();
    tell(me, {.kind = Event::NewMap, .text = stage().map});
    for (const auto& o : guests_)
        if (o.get() != &me) whoIs(me, o->place);
    for (const auto& o : guests_) whoIs(*o, me.place);
    notice(me, "Type .help in the chat to see the commands", "Digite .help no chat para ver os comandos");
    tellRules(&me);
    if (log && me.watches) log(me.name + " watches, " + std::to_string(watchers()) + " of " + std::to_string(settings_.watchers));
    else if (log) log(me.name + " joined, " + std::to_string(people()) + " of " + std::to_string(room_->places()));
}

void Host::whoIs(Guest& to, int place) {
    for (const auto& o : guests_)
        if (o->place == place) tell(to, {.kind = Event::Who, .who = uint8_t(place), .text = o->name});
}

void Host::tell(Guest& g, const Event& e) {
    PacketWriter w;
    write(w, e);
    if (++g.lastEvent == 0) g.lastEvent = 1;
    g.events.push_back({g.lastEvent, std::move(w.b)});
}

void Host::tellAll(const Event& e) {
    const bool ofMatch = e.kind == Event::Killed || e.kind == Event::Call, late = settings_.watchDelay > 0;
    for (auto& g : guests_)
        if (!ofMatch || !late || !g->watches) tell(*g, e);
    if (ofMatch && late) lateEvents_.emplace_back(now_, e);
}

void Host::drop(size_t which, No why, const std::string& how) {
    const std::unique_ptr<Guest> g = std::move(guests_[which]);
    guests_.erase(guests_.begin() + std::ptrdiff_t(which));
    if (!g->watches) room_->leave(g->place);
    refuse(g->at, g->nonce, why);
    tellAll({.kind = Event::Gone, .who = uint8_t(g->place)});
    if (log) log(g->name + " left: " + how);
}

void Host::data(Guest& g, ByteView p, double now) {
    if (!isClosed(p, g.keys.up)) return;
    PacketReader r{p.first(p.size() - kTag)};
    r.p = 9;
    if (!g.window.take(r.u32()) || !g.packets.take(now, 200, 300)) return;
    g.heard = now;
    g.open = true;
    const uint32_t clock = r.u32();
    const auto event = uint16_t(r.u16());
    while (r.good && !g.events.empty() && int16_t(uint16_t(event - g.events.front().number)) >= 0) g.events.pop_front();
    if (const auto ms = uint32_t(now * 1000); r.good && clock && clock <= ms) {
        const float ping = float(std::min(ms - clock, 5000u));
        g.ping = g.ping <= 0 ? ping : g.ping + (ping - g.ping) * .05f;
    }
    const uint32_t inputs = r.u8();
    if (r.good && inputs == 255) {
        g.heard = -1e9;  // goes away
        return;
    }
    for (uint32_t n = std::min(inputs, 16u); n && r.good; n--)
        if (const RoomInput i = readInput(r); r.good && !g.watches) room_->take(g.place, i);
    const auto number = uint16_t(r.u16());
    if (!r.good || !number || int16_t(uint16_t(number - g.chatted)) <= 0) return;
    const bool team = r.u8() != 0;
    const std::string said = cleanText(r.text(), kMostChat);
    if (!r.good) return;
    g.chatted = number;  // too many: they are lost, and do not wait for their turn
    if (!said.empty() && g.chats.take(now, 1, 4) && !command(g, said, now)) {
        if (g.watches && people()) {
            // they see where everybody is: what they say is only for the others who watch
            for (auto& o : guests_)
                if (o->watches) tell(*o, {.kind = Event::Chat, .who = uint8_t(g.place), .text = said});
            return;
        }
        const bool sides = team && !g.watches && room_->retake();
        for (auto& o : guests_)
            if (!sides || (!o->watches && room_->friends(size_t(o->place), size_t(g.place)))) tell(*o, {.kind = Event::Chat, .who = uint8_t(g.place), .flags = uint8_t(sides), .text = said});
    }
}

// Whoever is behind a wall and far from the ears is not sent: nobody can show what never came.
bool Host::shows(Guest& g, size_t other, double now) {
    if (!room_->retake()) return sees(g, size_t(g.place), other, now);
    if (room_->friends(size_t(g.place), other)) return true;
    if (room_->bots.list[size_t(g.place)].alive) return sees(g, size_t(g.place), other, now);
    // the dead of a side know what the living ones of it see, and no more: they may still be talking to them
    for (size_t i = 0; i < room_->bots.list.size(); i++)
        if (room_->bots.list[i].alive && room_->friends(size_t(g.place), i) && sees(g, i, other, now)) return true;
    return now - g.sawAt[other] < .6;
}

bool Host::sees(Guest& g, size_t who, size_t other, double now) {
    constexpr float kHears = 2400, kSoon = .25f;  // cm: a step is heard at 2200; seconds of going on, for both of them
    constexpr double kStays = .6;
    const Bots& bots = room_->bots;
    const Bot &me = bots.list[who], &o = bots.list[other];
    if (!me.alive) return true;  // the dead see the match
    const Vec3 d = o.j.pos - me.j.pos;
    bool seen = dot(d, d) < kHears * kHears;
    const World& w = *stage().world;
    const Vec3 eye = me.j.pos + Vec3{0, 0, me.j.eye};
    for (const float soon : {0.f, kSoon})
        for (const float ours : {0.f, kSoon})
            for (const float high : {25.f, o.j.height - 15})
                if (!seen) seen = w.isOpen(eye + Vec3{me.j.vel.x, me.j.vel.y, 0} * ours, o.j.pos + Vec3{o.j.vel.x, o.j.vel.y, 0} * soon + Vec3{0, 0, high});
    if (seen) g.sawAt[other] = now;
    return seen || now - g.sawAt[other] < kStays;
}

// What is the same for everybody.
void Host::fill(Snapshot& s, double now, bool lines, int except) const {
    const Bots& bots = room_->bots;
    s.tick = room_->tick();
    s.clock = uint32_t(now * 1000);
    s.wait = room_->match().wait();
    s.left = room_->match().clock().value_or(0);
    s.ended = room_->match().ended();
    s.goal = uint8_t(std::min(room_->match().goal(), 255));
    for (const auto& [step, shot] : shots_)
        if (int(shot.who) != except && s.shots.size() < 12) s.shots.push_back(shot);
    for (const Deathmatch::Pack& q : room_->match().packs())
        if (s.packs.size() < 16) s.packs.push_back({uint16_t(q.id), q.at, q.left});
    if (lines)
        for (size_t i = 0; i < bots.list.size(); i++) {
            const auto& f = room_->match().fighter(int(i) + 1);
            Line l{uint8_t(i), room_->person(i), uint16_t(f.kills), uint16_t(f.deaths), 0};
            for (const auto& o : guests_)
                if (o->place == int(i)) l.ping = uint16_t(o->ping);
            s.lines.push_back(l);
        }
    if (const RetakeMatch* m = room_->retake()) {
        Snapshot::Retake k;
        k.round = uint8_t(m->round()), k.won[0] = uint8_t(m->won(0)), k.won[1] = uint8_t(m->won(1));
        k.attackers = uint8_t(m->attackers()), k.end = m->end(), k.winner = uint8_t(m->winner());
        const Spike& spike = m->planted();
        k.state = uint8_t(spike.state()), k.holder = spike.holder() < 0 ? uint8_t(255) : uint8_t(spike.holder()), k.quick = spike.quick;
        k.at = spike.pos(), k.yaw = spike.yaw(), k.left = spike.left(), k.progress = spike.progress();
        for (size_t i = 0; i < bots.list.size(); i++) k.living |= uint16_t(uint32_t(bots.list[i].alive) << i);
        s.retake = k;
    }
}

Snapshot Host::seen(double now, bool lines) const {
    Snapshot s;
    fill(s, now, lines, -1);
    for (size_t i = 0; i < room_->bots.list.size(); i++) {
        const Bot& o = room_->bots.list[i];
        s.lives.push_back(uint8_t(o.alive ? std::clamp(int(std::ceil(o.life)), 0, 255) : 0));
        if (o.alive) s.others.push_back({uint8_t(i), uint8_t(o.gun), o.j.onGround, o.zoomed, o.safe > 0, o.tReload < 2, o.j.pos, o.j.vel, o.yaw, o.motion.pitch, o.j.height});
    }
    return s;
}

// In the order it was, and never before its time.
void Host::showLate(double now) {
    const double until = now - double(settings_.watchDelay);
    while (!lateEvents_.empty() && lateEvents_.front().first <= until) {
        for (auto& g : guests_)
            if (g->watches) tell(*g, lateEvents_.front().second);
        lateEvents_.pop_front();
    }
    while (late_.size() > 1 && late_[1].first <= until) late_.pop_front();
    Snapshot s;
    if (!late_.empty() && late_.front().first <= until) s = late_.front().second;
    else s.wait = late_.empty() ? settings_.watchDelay : float(late_.front().first - until);  // nothing that old yet
    s.clock = uint32_t(now * 1000);
    for (auto& g : guests_)
        if (g->watches) send(*g, s, now);
}

void Host::snapshot(Guest& g, double now, bool lines) {
    if (g.watches) return send(g, seen(now, lines), now);
    const Bots& bots = room_->bots;
    if (size_t(g.place) >= bots.list.size()) return;
    const Bot& me = bots.list[size_t(g.place)];
    const Room::Person& p = room_->person(g.place);
    Snapshot s;
    fill(s, now, lines, g.place);
    s.done = p.done;
    s.alive = me.alive;
    s.safe = me.safe > 0;
    s.life = p.life;
    s.gun = uint8_t(me.alive ? me.gun : p.gun);
    s.health = me.alive ? int(std::ceil(me.life)) : 0;
    s.bullets = p.bullets, s.reserve = p.reserve, s.reloads = p.reloads;
    s.yaw = me.yaw;
    s.mine = me.j;
    for (size_t i = 0; i < bots.list.size(); i++) {
        const Bot& o = bots.list[i];
        if (int(i) == g.place || !o.alive || !shows(g, i, now)) continue;
        s.others.push_back({uint8_t(i), uint8_t(o.gun), o.j.onGround, o.zoomed, o.safe > 0, o.tReload < 2, o.j.pos, o.j.vel, o.yaw, o.motion.pitch, o.j.height});
    }
    send(g, s, now);
}

void Host::send(Guest& g, const Snapshot& s, double now) {
    PacketWriter w = open(ToGame, g.id, ++g.sent);
    w.u8(uint32_t(g.place));
    write(w, s);
    size_t used = 0;
    uint32_t n = 0;
    while (n < g.events.size() && n < 40 && used + g.events[n].bytes.size() + 2 <= kEventBytes) used += g.events[n++].bytes.size() + 2;
    // shots and the score come again; what is left has to fit
    while (n && w.b.size() + used + 1 + kTag > kMostBytes) used -= g.events[--n].bytes.size() + 2;
    w.u8(n);
    for (uint32_t k = 0; k < n; k++) w.u16(g.events[k].number), w.bytes(g.events[k].bytes);
    if (w.b.size() + kTag > kMostBytes) return;
    // who cannot take so much gets fewer
    if (!g.bytes.take(now, float(settings_.mostKbps) * 125, float(settings_.mostKbps) * 62, float(w.b.size() + 28))) return;
    const auto sealed = wire::close(std::move(w), g.keys.down);
    counts.out++;
    counts.bytesOut += sealed.size();
    send_(g.at, sealed);
}

// What happened in this step, for whoever has to know.
void Host::gather() {
    Bots& bots = room_->bots;
    const auto guest = [&](int place) -> Guest* {
        for (auto& g : guests_)
            if (g->place == place) return g.get();
        return nullptr;
    };
    for (const BotShot& q : bots.shots) {
        if (!++shotsMade_) shotsMade_ = 1;
        shots_.emplace_back(steps_, wire::Shot{shotsMade_, uint8_t(q.who), uint8_t(q.gun), q.from, q.dir, q.dist, q.hits >= 0});
        if (q.hits < 0) continue;
        const uint8_t flags = uint8_t(uint32_t(q.regionHit == Head) | uint32_t(q.wall) << 1 | uint32_t(q.kills) << 2);
        if (Guest* g = guest(q.who)) tell(*g, {Event::Struck, uint8_t(q.hits), 255, uint8_t(q.gun), flags, q.took, q.struck, {}});
        if (Guest* g = guest(q.hits)) tell(*g, {Event::Hurt, uint8_t(q.who), 255, uint8_t(q.gun), flags, q.took, q.from, {}});
    }
    for (const BotKill& k : bots.kills)
        tellAll({Event::Killed, uint8_t(k.by), uint8_t(k.who), uint8_t(k.gun), uint8_t(uint32_t(k.head) | uint32_t(k.wall) << 1), 0, {}, {}});
    for (const auto& c : room_->takeCalls()) tellAll({.kind = Event::Call, .who = uint8_t(c.who - 1), .other = uint8_t(c.kind)});
    bots.shots.clear();
    bots.kills.clear();
    bots.steps.clear();
    bots.crossings.clear();
    while (!shots_.empty() && steps_ - shots_.front().first > kShotSteps) shots_.pop_front();
}

void Host::step(double now) {
    steps_++;
    now_ = now;
    if (settings_.watchDelay > 0 && !watchers()) {
        // nobody to show it to: only as much as the delay is kept
        const double until = now - double(settings_.watchDelay);
        while (!late_.empty() && late_.front().first < until) late_.pop_front();
        while (!lateEvents_.empty() && lateEvents_.front().first < until) lateEvents_.pop_front();
    }
    for (size_t i = guests_.size(); i-- > 0;) {
        Guest& g = *guests_[i];
        // a join that never went on was perhaps nobody
        if (now - g.heard > (g.open ? settings_.silent : 3)) drop(i, No::Silent, g.heard < 0 ? "goodbye" : "no answer");
        else if (g.events.size() > kMostEvents) drop(i, No::Silent, "too far behind");
        else if (settings_.mostPing > 0 && g.ping > float(settings_.mostPing)) {
            if (g.late == 0) g.late = now;
            if (now - g.late > 8) drop(i, No::Ping, "ping");
        } else g.late = 0;
    }
    votes(now);
    if (room_->over() || going_)
        if (auto other = next ? next() : stage_) begin(std::move(other));
    room_->step();
    gather();
    // not all of them in the same step
    const uint32_t each = std::max(1u, uint32_t(std::lround(128.f / float(settings_.updates))));
    if (settings_.watchDelay > 0 && steps_ % each == 0) {
        // kept also with nobody watching, or the first seconds would be empty
        if (!guests_.empty()) late_.emplace_back(now, seen(now, (steps_ / each) % 16 == 0));
        if (watchers()) showLate(now);
    }
    for (size_t i = 0; i < guests_.size(); i++)
        if (!(guests_[i]->watches && settings_.watchDelay > 0) && (steps_ + i) % each == 0) snapshot(*guests_[i], now, (steps_ / each) % 16 == uint32_t(i) % 16);
}

void Host::close() {
    while (!guests_.empty()) drop(guests_.size() - 1, No::Closed, "the server closed");
}
