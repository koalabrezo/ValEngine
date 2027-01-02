#include "net/guest.h"
#include <algorithm>
#include <utility>

using namespace wire;

namespace {
    constexpr size_t kSends = 8;  // inputs in each packet: the last ones go again, since any packet may be lost
    constexpr size_t kKeeps = 128;  // and played again here over the last snapshot
    constexpr int kSaysFor = 40;  // packets each line of chat goes in
}

void Link::begin(const std::string& name, const std::string& password, double now, bool watches) {
    const Send send = std::move(send_);
    const auto known = std::move(files);
    *this = Link(send);
    files = known;
    name_ = name;
    password_ = password;
    watches_ = watches;
    randomBytes(nonce_);
    state_ = Asking;
    began_ = tried_ = now;
    hello();
}

void Link::hello() {
    PacketWriter w = open(Hello);
    w.bytes(nonce_);
    w.u16(kProtocol);
    w.fill(kAsks);
    send_(w.b);
}

void Link::join() {
    PacketWriter w = open(Join);
    w.bytes(nonce_);
    w.u32(cookieTime_);
    w.bytes(cookie_);
    w.bytes(proof(password_, nonce_, cookie_));
    w.u64(files_);
    w.text(name_);
    w.u8(watches_);
    w.fill(kAsks);
    send_(w.b);
}

void Link::got(ByteView p, double now) {
    if (state_ == Off || state_ == Out || p.size() < 5 || p.size() > kMostBytes) return;
    PacketReader r{p};
    if (r.u32() != kMagic) return;
    const uint32_t type = r.u8();
    if (type == Refuse || type == Challenge) {
        Nonce n;
        r.bytes(n);
        if (!r.good || n != nonce_) return;
        if (type == Refuse) {
            const uint32_t why = r.u8();
            state_ = Out;
            why_ = why > 0 && why <= uint32_t(No::Closed) ? No(why) : No::Closed;
            return;
        }
        if (state_ != Asking) return;
        cookieTime_ = r.u32();
        r.bytes(cookie_);
        r.u64();
        map_ = cleanText(r.text(), 40);
        if (!r.good) return;
        const auto mine = files ? files(map_) : std::nullopt;
        if (!mine) {
            state_ = Out;
            why_ = No::Map;
            return;
        }
        files_ = *mine;
        keys_ = keys(password_, nonce_, cookie_);
        state_ = Joining;
        began_ = tried_ = now;
        return join();
    }
    if (type != ToGame || (state_ != Joining && state_ != In) || !isClosed(p, keys_.down)) return;
    r.b = p.first(p.size() - kTag);
    const uint32_t id = r.u32();
    if (state_ == In && id != id_) return;
    const uint32_t number = r.u32();
    if (!window_.take(number)) return;
    Snapshot s;
    const uint32_t place = r.u8();
    if ((watches_ ? !isWatcher(int(place)) : place >= uint32_t(Room::kMostPlaces)) || !read(r, s)) return;
    const uint32_t count = r.u8();
    id_ = id;
    place_ = int(place);
    state_ = In;
    heard_ = now;
    // what happened comes in order, each thing once; the state only forward
    for (uint32_t k = 0; k < count && r.good; k++) {
        const auto n = uint16_t(r.u16());
        Event e = readEvent(r);
        if (!r.good) break;
        const uint16_t next = uint16_t(event_ + 1) ? uint16_t(event_ + 1) : uint16_t(1);
        if (n != next) continue;
        event_ = n;
        if (e.kind == Event::Who && e.who < names_.size()) names_[e.who] = e.text;
        if (e.kind == Event::Gone && e.who < names_.size()) e.text = std::exchange(names_[e.who], {});
        if (e.kind == Event::NewMap) map_ = e.text;
        events.push_back(std::move(e));
    }
    constexpr size_t kShots = 12, kMostShots = 256;  // of each packet; and waiting, for a server that makes them up
    for (size_t k = 0; k < std::min(s.shots.size(), kShots); k++)
        if (const wire::Shot& q = s.shots[k]; shots.size() < kMostShots && (!lastShot_ || int16_t(uint16_t(q.number - lastShot_)) > 0)) shots.push_back(q), lastShot_ = q.number;
    if (s.clock < last_.clock) return;
    if (!s.lines.empty()) lines_ = s.lines;
    clock_ = s.clock;
    clockAt_ = now;
    last_ = std::move(s);
    while (!sent_.empty() && sent_.front().number <= last_.done) sent_.pop_front();
    fresh = true;
}

void Link::update(double now) {
    constexpr double kAgain = .4, kGivesUp = 6, kSilent = 8;
    if (state_ == Asking || state_ == Joining) {
        if (now - began_ > kGivesUp) {
            state_ = Out;
            why_ = No::Silent;
        } else if (now - tried_ > kAgain) {
            tried_ = now;
            state_ == Asking ? hello() : join();
        }
    } else if (state_ == In && now - heard_ > kSilent) {
        state_ = Out;
        why_ = No::Silent;
    }
}

void Link::press(RoomInput i) {
    if (state_ != In || watches_) return;
    i.number = ++pressed_;
    i.life = last_.life;
    i.sawTick = sawTick;
    sent_.push_back(i);
    if (sent_.size() > kKeeps) sent_.pop_front();
}

void Link::flush(double now) {
    if (state_ != In) return;
    PacketWriter w = open(ToServer, id_, ++number_);
    // the time it stayed here is not of the way
    w.u32(clock_ ? clock_ + uint32_t((now - clockAt_) * 1000) : 0);
    w.u16(event_);
    const size_t n = std::min(sent_.size(), kSends);
    w.u8(uint32_t(n));
    for (size_t k = sent_.size() - n; k < sent_.size(); k++) write(w, sent_[k]);
    if (!said_.empty()) {
        w.u16(uint16_t(saying_ / kSaysFor + 1));
        w.u8(said_.front().second);
        w.text(said_.front().first);
        if (++saying_ % kSaysFor == 0) said_.pop_front();
    } else w.u16(0);
    send_(close(std::move(w), keys_.up));
}

void Link::say(const std::string& text, bool team) {
    if (std::string s = cleanText(text, 120); !s.empty() && said_.size() < 8) said_.emplace_back(std::move(s), team);
}

void Link::leave() {
    if (state_ == In) {
        PacketWriter w = open(ToServer, id_, ++number_);
        w.u32(0), w.u16(event_), w.u8(255);  // that many inputs: goes away
        const auto b = close(std::move(w), keys_.up);
        for (int k = 0; k < 2; k++) send_(b);
    }
    state_ = Off;
}

std::vector<uint8_t> Link::ask(const Nonce& nonce) {
    PacketWriter w = open(Ask);
    w.bytes(nonce);
    w.fill(kAsks);
    return std::move(w.b);
}

std::optional<ServerInfo> Link::info(ByteView p, const Nonce& nonce) {
    PacketReader r{p};
    if (r.u32() != kMagic || r.u8() != Info) return {};
    Nonce n;
    r.bytes(n);
    ServerInfo i;
    i.protocol = uint16_t(r.u16());
    i.name = cleanText(r.text(), 48), i.map = cleanText(r.text(), 40), i.mode = cleanText(r.text(), 24);
    i.people = uint8_t(r.u8()), i.places = uint8_t(r.u8()), i.goal = uint8_t(r.u8());
    const uint32_t f = r.u8();
    i.bots = f & 1, i.password = f & 2;
    i.watchers = uint8_t(r.u8()), i.seats = uint8_t(r.u8());
    if (!r.good || n != nonce) return {};
    return i;
}
