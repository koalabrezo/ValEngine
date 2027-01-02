#include "net/wire.h"
#include <algorithm>

namespace wire {
    Nonce proof(const std::string& password, const Nonce& mine, const Nonce& cookie) {
        const Digest d = hmac(bytesOf(password), {bytesOf("join"), mine, cookie});
        Nonce n;
        std::copy_n(d.begin(), n.size(), n.begin());
        return n;
    }
    Keys keys(const std::string& password, const Nonce& mine, const Nonce& cookie) {
        return {hmac(bytesOf(password), {bytesOf("up"), mine, cookie}), hmac(bytesOf(password), {bytesOf("down"), mine, cookie})};
    }

    PacketWriter open(Type t) {
        PacketWriter w;
        w.u32(kMagic);
        w.u8(t);
        return w;
    }
    PacketWriter open(Type t, uint32_t connection, uint32_t number) {
        PacketWriter w = open(t);
        w.u32(connection);
        w.u32(number);
        return w;
    }
    std::vector<uint8_t> close(PacketWriter w, const Digest& key) {
        const Digest d = hmac(key, {w.b});
        w.bytes({d.data(), kTag});
        return std::move(w.b);
    }
    bool isClosed(ByteView p, const Digest& key) {
        if (p.size() < kHead + kTag) return false;
        const Digest d = hmac(key, {p.first(p.size() - kTag)});
        return sameBytes({d.data(), kTag}, p.last(kTag));
    }

    bool Window::take(uint32_t n) {
        if (n == 0) return false;
        if (n > newest) {
            const uint32_t by = n - newest;
            seen = by >= 64 ? 0 : seen << by;
            seen |= 1;
            newest = n;
            return true;
        }
        const uint32_t back = newest - n;
        if (back >= 64 || seen >> back & 1) return false;
        seen |= uint64_t(1) << back;
        return true;
    }

    std::string cleanText(const std::string& s, size_t most) {
        std::string r;
        for (size_t i = 0; i < s.size();) {
            const auto c = uint8_t(s[i]);
            const size_t n = c < 0x80 ? 1 : c >> 5 == 6 ? 2 : c >> 4 == 14 ? 3 : c >> 3 == 30 ? 4 : 0;
            if (!n || i + n > s.size()) { i++; continue; }
            uint32_t v = n == 1 ? c : c & (0x7fu >> n);
            bool good = true;
            for (size_t k = 1; k < n; k++) good &= uint8_t(s[i + k]) >> 6 == 2, v = v << 6 | (uint8_t(s[i + k]) & 63);
            if (!good) { i++; continue; }
            constexpr uint32_t kLeast[]{0, 0, 0x80, 0x800, 0x10000};
            // controls, marks that turn the writing around or take no room, and what is not a character
            const bool bad = v < 32 || (v >= 0x7f && v < 0xa0) || (v >= 0x200b && v <= 0x200f) || (v >= 0x2028 && v <= 0x202e) || (v >= 0x2060 && v <= 0x206f)
                || v == 0xfeff || (v >= 0xd800 && v < 0xe000) || v > 0x10ffff || v < kLeast[n];
            if (!bad) {
                if (r.size() + n > most) break;
                r.append(s, i, n);
            }
            i += n;
        }
        const size_t from = r.find_first_not_of(' '), to = r.find_last_not_of(' ');
        return from == std::string::npos ? "" : r.substr(from, to - from + 1);
    }

    void write(PacketWriter& w, const Event& e) {
        w.u8(e.kind), w.u8(e.who), w.u8(e.other), w.u8(e.gun), w.u8(e.flags);
        if (e.kind == Event::Struck || e.kind == Event::Hurt) w.f32(e.amount), w.place(e.at);
        if (e.kind == Event::Who || e.kind == Event::Chat || e.kind == Event::NewMap || e.kind == Event::Notice) w.text(e.text);
    }
    Event readEvent(PacketReader& r) {
        Event e;
        const uint32_t kind = r.u8();
        if (kind > Event::Notice) r.good = false;
        else e.kind = Event::Kind(kind);
        e.who = uint8_t(r.u8()), e.other = uint8_t(r.u8()), e.gun = uint8_t(r.u8()), e.flags = uint8_t(r.u8());
        if (e.gun >= kBotGuns) e.gun = 0;
        if (e.kind == Event::Struck || e.kind == Event::Hurt) e.amount = r.f32(), e.at = r.place();
        if (e.kind == Event::Who || e.kind == Event::Chat || e.kind == Event::NewMap || e.kind == Event::Notice) e.text = cleanText(r.text(), 160);
        return e;
    }

    void write(PacketWriter& w, const Snapshot& s) {
        w.u32(s.tick), w.u32(s.done), w.u32(s.clock);
        w.f32(s.wait), w.f32(s.left);
        w.u8(uint32_t(s.ended) | uint32_t(s.alive) << 1 | uint32_t(s.safe) << 2 | uint32_t(s.mine.onGround) << 3);
        w.u8(s.life), w.u8(s.gun), w.u8(s.goal);
        w.u16(uint32_t(std::max(0, s.health))), w.u8(uint32_t(std::clamp(s.bullets, 0, 255))), w.u16(uint32_t(std::max(0, s.reserve)));
        w.f32(s.reloads), w.f32(s.yaw);
        const Player& p = s.mine;
        w.vec(p.pos), w.vec(p.vel);
        for (const float v : {p.height, p.eye, p.groundZ, p.output, p.apex, p.peakFeet, p.tLanded, p.landingForce, p.tTagged[0], p.tTagged[1], p.tTagged[2]}) w.f32(v);
        w.u8(uint32_t(s.others.size()));
        for (const Other& o : s.others) {
            w.u8(o.place), w.u8(o.gun);
            w.u8(uint32_t(o.ground) | uint32_t(o.zoomed) << 1 | uint32_t(o.safe) << 2 | uint32_t(o.reloads) << 3);
            w.place(o.pos), w.speed(o.vel), w.angle(o.yaw), w.angle(o.pitch), w.u8(uint32_t(std::clamp(o.height, 0.f, 255.f)));
        }
        w.u8(uint32_t(s.shots.size()));
        for (const Shot& q : s.shots) {
            w.u16(q.number), w.u8(q.who), w.u8(q.gun), w.u8(q.hits);
            w.place(q.from), w.angle(std::atan2(q.dir.y, q.dir.x)), w.angle(std::atan2(q.dir.z, std::hypot(q.dir.x, q.dir.y))), w.u16(uint32_t(std::clamp(q.dist, 0.f, 65000.f)));
        }
        w.u8(uint32_t(s.packs.size()));
        for (const Pack& p : s.packs) w.u16(p.id), w.place(p.at), w.u8(uint32_t(std::clamp(p.left * 10, 0.f, 255.f)));
        w.u8(uint32_t(s.lines.size()));
        for (const Line& l : s.lines) w.u8(l.place | uint32_t(l.person) << 7), w.u16(l.kills), w.u16(l.deaths), w.u16(l.ping);
        w.u8(s.retake.has_value());
        if (const auto& k = s.retake) {
            w.u8(k->round), w.u8(k->won[0]), w.u8(k->won[1]);
            w.u8(uint32_t(k->attackers) | uint32_t(k->end) << 1 | uint32_t(k->winner) << 3 | uint32_t(k->state) << 4 | uint32_t(k->quick) << 6);
            w.u8(k->holder), w.u16(k->living), w.place(k->at), w.angle(k->yaw);
            w.u16(uint32_t(std::clamp(k->left * 1000, 0.f, 65000.f))), w.u16(uint32_t(std::clamp(k->progress * 1000, 0.f, 65000.f)));
        }
        w.u8(uint32_t(s.lives.size()));
        for (const uint8_t v : s.lives) w.u8(v);
    }

    bool read(PacketReader& r, Snapshot& s) {
        s = {};
        s.tick = r.u32(), s.done = r.u32(), s.clock = r.u32();
        s.wait = r.f32(), s.left = r.f32();
        const uint32_t f = r.u8();
        s.ended = f & 1, s.alive = f & 2, s.safe = f & 4, s.mine.onGround = f & 8;
        s.life = uint8_t(r.u8()), s.gun = uint8_t(r.u8()), s.goal = uint8_t(r.u8());
        s.health = int(r.u16()), s.bullets = int(r.u8()), s.reserve = int(r.u16());
        s.reloads = r.f32(), s.yaw = r.f32();
        Player& p = s.mine;
        p.pos = r.vec(), p.vel = r.vec();
        for (float* v : {&p.height, &p.eye, &p.groundZ, &p.output, &p.apex, &p.peakFeet, &p.tLanded, &p.landingForce, &p.tTagged[0], &p.tTagged[1], &p.tTagged[2]}) *v = r.f32();
        for (uint32_t n = r.u8(); n && r.good; n--) {
            Other o;
            o.place = uint8_t(r.u8()), o.gun = uint8_t(r.u8());
            const uint32_t g = r.u8();
            o.ground = g & 1, o.zoomed = g & 2, o.safe = g & 4, o.reloads = g & 8;
            o.pos = r.place(), o.vel = r.speed(), o.yaw = r.angle(), o.pitch = r.angle(), o.height = float(r.u8());
            if (o.place >= Room::kMostPlaces || o.gun >= kBotGuns) return false;
            s.others.push_back(o);
        }
        for (uint32_t n = r.u8(); n && r.good; n--) {
            Shot q;
            q.number = uint16_t(r.u16()), q.who = uint8_t(r.u8()), q.gun = uint8_t(r.u8()), q.hits = r.u8() != 0;
            q.from = r.place();
            const float yaw = r.angle(), pitch = r.angle();
            q.dir = {std::cos(yaw) * std::cos(pitch), std::sin(yaw) * std::cos(pitch), std::sin(pitch)};
            q.dist = float(r.u16());
            if (q.who >= Room::kMostPlaces || q.gun >= kBotGuns) return false;
            s.shots.push_back(q);
        }
        for (uint32_t n = r.u8(); n && r.good; n--) {
            Pack p;
            p.id = uint16_t(r.u16()), p.at = r.place(), p.left = float(r.u8()) / 10;
            s.packs.push_back(p);
        }
        for (uint32_t n = r.u8(); n && r.good; n--) {
            Line l;
            const uint32_t q = r.u8();
            l.place = q & 127, l.person = q & 128;
            l.kills = uint16_t(r.u16()), l.deaths = uint16_t(r.u16()), l.ping = uint16_t(r.u16());
            if (l.place >= Room::kMostPlaces) return false;
            s.lines.push_back(l);
        }
        if (r.u8()) {
            Snapshot::Retake k;
            k.round = uint8_t(r.u8()), k.won[0] = uint8_t(r.u8()), k.won[1] = uint8_t(r.u8());
            const uint32_t q = r.u8();
            k.attackers = q & 1, k.end = q >> 1 & 3, k.winner = q >> 3 & 1, k.state = uint8_t(q >> 4 & 3), k.quick = q >> 6 & 1;
            k.holder = uint8_t(r.u8()), k.living = uint16_t(r.u16()), k.at = r.place(), k.yaw = r.angle();
            k.left = float(r.u16()) / 1000, k.progress = float(r.u16()) / 1000;
            if (k.state > Spike::Exploded) return false;
            s.retake = k;
        }
        const uint32_t lives = r.u8();
        if (lives > uint32_t(Room::kMostPlaces)) return false;
        for (uint32_t n = lives; n && r.good; n--) s.lives.push_back(uint8_t(r.u8()));
        return r.good && s.gun < kBotGuns;
    }

    void write(PacketWriter& w, const RoomInput& i) {
        w.u32(i.number), w.u32(i.sawTick), w.u8(i.life);
        w.u8(uint8_t(int8_t(std::lround(i.forward * 100)))), w.u8(uint8_t(int8_t(std::lround(i.side * 100))));
        w.f32(i.yaw), w.f32(i.pitch);
        w.u8(uint32_t(i.jump) | uint32_t(i.crouch) << 1 | uint32_t(i.walk) << 2 | uint32_t(i.fire) << 3 | uint32_t(i.aim) << 4 | uint32_t(i.reload) << 5 | uint32_t(i.knife) << 6 | uint32_t(i.use) << 7);
        w.u8(uint8_t(int8_t(i.buys)));
    }
    RoomInput readInput(PacketReader& r) {
        RoomInput i;
        i.number = r.u32(), i.sawTick = r.u32(), i.life = uint8_t(r.u8());
        i.forward = float(int8_t(r.u8())) / 100, i.side = float(int8_t(r.u8())) / 100;
        i.yaw = r.f32(), i.pitch = r.f32();
        const uint32_t f = r.u8();
        i.jump = f & 1, i.crouch = f & 2, i.walk = f & 4, i.fire = f & 8, i.aim = f & 16, i.reload = f & 32, i.knife = f & 64, i.use = f & 128;
        i.buys = int8_t(r.u8());
        return i;
    }
}
