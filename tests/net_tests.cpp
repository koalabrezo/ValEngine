// The server and the game through a bad network: what gets lost, comes twice, comes late, or was never theirs.
#include "net/guest.h"
#include "net/host.h"
#include "net/online_match.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <random>
static int failures = 0;

static void verifies(const char* name, float v, float lo, float hi) {
    const bool ok = v >= lo && v <= hi;
    std::printf("%s %-66s %.3f (expected %.3f to %.3f)\n", ok ? "ok   " : "FAIL", name, v, lo, hi);
    failures += !ok;
}

static std::shared_ptr<const Stage> stage(const std::string& name, uint64_t files) {
    auto world = std::make_shared<World>();
    world->add({{-3500, -2600, -50}, {3500, 2600, 0}});
    world->add({{-200, -2600, 0}, {-140, 2600, 400}});
    world->prepare();
    auto s = std::make_shared<Stage>();
    s->map = name;
    s->files = files;
    for (int x = 0; x < 7; x++)
        for (int y = 0; y < 5; y++) s->starts.push_back({{-2700.f + 900 * float(x), -1800.f + 900 * float(y), 0}, {0, 1.5f, 3}, (x + y) % 2 == 0});
    auto ways = std::make_shared<Ways>();
    ways->find(*world, {s->starts[0].feet, s->starts[30].feet});
    s->world = world;
    s->ways = ways;
    return s;
}

static Address address(uint8_t last, uint16_t port) {
    Address a;
    a.ip[10] = a.ip[11] = 0xff, a.ip[12] = 10, a.ip[15] = last;
    a.port = port;
    return a;
}

static std::string hex(ByteView b) {
    std::string s;
    for (uint8_t v : b) s += "0123456789abcdef"[v >> 4], s += "0123456789abcdef"[v & 15];
    return s;
}

// Everybody in the same network, which loses, repeats and delays.
struct Net {
    float loses = 0, repeats = 0;
    double delay = .02, wobbles = 0, now = 100;
    std::mt19937 rng{5};
    struct Going { double at; bool up; Address who; std::vector<uint8_t> b; };
    std::vector<Going> going;
    Host host;
    struct Game { Address at; std::unique_ptr<Link> link; RoomInput keys; };
    std::vector<std::unique_ptr<Game>> games;
    uint64_t files = 77;
    std::vector<std::shared_ptr<const Stage>> stages;
    size_t at = 0;
    Net(HostSettings s, std::vector<std::shared_ptr<const Stage>> all)
        : host(s, all[0], [this](const Address& to, ByteView b) { put(false, to, b); }), stages(all) {
        host.next = [this] { return stages[++at % stages.size()]; };
    }
    void put(bool up, const Address& who, ByteView b) {
        std::uniform_real_distribution<float> u(0, 1);
        if (u(rng) < loses) return;
        for (int k = u(rng) < repeats ? 2 : 1; k; k--) going.push_back({now + delay + wobbles * u(rng), up, who, {b.begin(), b.end()}});
    }
    Game& join(uint8_t last, const std::string& name, const std::string& password = "", bool watches = false) {
        auto g = std::make_unique<Game>();
        g->at = address(last, 4000);
        const Address at = g->at;
        g->link = std::make_unique<Link>([this, at](ByteView b) { put(true, at, b); });
        g->link->files = [this](const std::string&) { return std::optional<uint64_t>(files); };
        g->link->begin(name, password, now, watches);
        games.push_back(std::move(g));
        return *games.back();
    }
    void run(float seconds) {
        for (int k = 0; k < int(seconds * 128); k++) {
            now += kStep;
            for (size_t i = 0; i < going.size();) {
                if (going[i].at > now) { i++; continue; }
                const Going g = std::move(going[i]);
                going.erase(going.begin() + std::ptrdiff_t(i));
                if (g.up) host.got(g.who, g.b, now);
                else for (auto& q : games) if (q->at == g.who) q->link->got(g.b, now);
            }
            for (auto& q : games) {
                q->link->update(now);
                q->link->sawTick = q->link->last().tick;
                q->link->press(q->keys);
                if (k % 2 == 0) q->link->flush(now);
            }
            host.step(now);
        }
    }
};

int main() {
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    std::printf("== closing packets ==\n");
    verifies("SHA-256 of abc", float(hex(Sha256().add(wire::bytesOf("abc")).end()) == "ba7816bf8f01cfea414140de5dae2223" "b00361a396177a9cb410ff61f20015ad"), 1, 1);
    verifies("   and of two blocks", float(hex(Sha256().add(wire::bytesOf("abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq")).end())
        == "248d6a61d20638b8e5c026930c3e6039" "a33ce45964ff2167f6ecedd419db06c1"), 1, 1);
    verifies("HMAC of RFC 4231", float(hex(hmac(wire::bytesOf("Jefe"), {wire::bytesOf("what do ya want "), wire::bytesOf("for nothing?")}))
        == "5bdcc146bf60754e6a042426089575c7" "5a003f089d2739839dec58b964ec3843"), 1, 1);
    {
        wire::Window w;
        verifies("each number counts once", float(w.take(5) && !w.take(5) && w.take(3) && !w.take(3) && w.take(90) && !w.take(5) && w.take(60) && !w.take(0)), 1, 1);
        verifies("a name is one clean line", float(wire::cleanText("  a\n\x1b[31mb\xe2\x80\xae" "c\xff\xc0\x80  ", 20) == "a[31mbc"), 1, 1);
        verifies("   that is not cut in the middle of a letter", float(wire::cleanText("\xc3\xa7\xc3\xa7\xc3\xa7", 5).size()), 4, 4);
        PacketWriter p;
        p.place({-1234.5f, 99999.25f, -.0625f});
        PacketReader r{p.b};
        const Vec3 v = r.place();
        verifies("a place comes back as it was", float(v.x == -1234.5f && v.y == 99999.25f && v.z == -.0625f && r.good && r.left() == 0), 1, 1);
        r.u32();
        verifies("   and past the end nothing is good", float(r.good), 0, 0);
    }
    const auto one = stage("Ascent", 77), two = stage("Bind", 77);

    std::printf("== getting in ==\n");
    HostSettings s;
    s.password = "secret";
    s.room.places = 4;
    {
        Net n(s, {one});
        auto& a = n.join(1, "Ana", "secret");
        auto& b = n.join(2, "Bia", "wrong");
        n.run(1);
        verifies("with the password", float(a.link->state() == Link::In && n.host.people() == 1), 1, 1);
        verifies("without it, no, and it is told why", float(b.link->state() == Link::Out && b.link->why() == wire::No::Password), 1, 1);
        auto& c = n.join(3, "Ana", "secret");
        n.run(1);
        verifies("two with the same name are told apart", float(a.link->names()[size_t(c.link->place())] == "Ana 2"), 1, 1);
        n.files = 78;
        auto& d = n.join(4, "Duda", "secret");
        n.run(1);
        verifies("with another version of the map, no", float(d.link->why() == wire::No::Files), 1, 1);
        n.files = 77;
        n.join(5, "E", "secret"), n.join(6, "F", "secret");
        auto& g = n.join(7, "G", "secret");
        n.run(1);
        verifies("nor when it is full", float(g.link->why() == wire::No::Full && n.host.people() == 4), 1, 1);
        a.link->leave();
        n.run(.3f);
        verifies("who leaves is out at once", float(n.host.people()), 3, 3);
        verifies("   and the others know", float(c.link->names()[size_t(0)].empty()), 1, 1);
        c.link->leave();
        n.games.erase(n.games.begin() + 2);
        n.run(.2f);
        for (size_t i = 0; i < n.games.size(); i++)
            if (n.games[i]->link->state() == Link::In) { n.games.erase(n.games.begin() + std::ptrdiff_t(i)); break; }
        n.run(9);
        const int before = n.host.people();
        n.run(3);
        verifies("who stops answering goes out in some seconds", float(before - n.host.people()), 1, 1);
    }

    std::printf("== strangers ==\n");
    {
        Net n(s, {one});
        std::mt19937 rng(9);
        const Address who = address(66, 9);
        uint64_t sent = 0;
        for (int type = 0; type < 9; type++)
            for (int k = 0; k < 3000; k++) {
                std::vector<uint8_t> b(rng() % 1400);
                for (auto& v : b) v = uint8_t(rng());
                if (b.size() > 5) b[0] = 0x43, b[1] = 0x56, b[2] = 0x43, b[3] = 0x45, b[4] = uint8_t(type);
                sent += b.size();
                n.host.got(who, b, n.now += .0001);
            }
        verifies("nothing thrown at it gets in", float(n.host.people()), 0, 0);
        verifies("   and it says much less than what it hears", float(n.host.counts.bytesOut) / float(sent), 0, .05f);
        // one question, one answer
        PacketWriter h = wire::open(wire::Hello);
        h.bytes(wire::Nonce{1, 2, 3});
        h.u16(wire::kProtocol);
        h.fill(wire::kAsks);
        n.now += 60;
        const uint64_t was = n.host.counts.bytesOut;
        n.host.got(address(9, 9), h.b, n.now);
        verifies("an answer is shorter than its question", float(n.host.counts.bytesOut - was), 20, float(h.b.size()));
        h.b.resize(60);
        const uint64_t quiet = n.host.counts.out;
        n.host.got(address(10, 9), h.b, n.now);
        verifies("   and there is none for a short one", float(n.host.counts.out - quiet), 0, 0);
        int answers = 0;
        h.fill(wire::kAsks);
        for (int k = 0; k < 1000; k++) {
            const uint64_t w = n.host.counts.out;
            n.host.got(address(11, uint16_t(k)), h.b, n.now += .0001);
            answers += n.host.counts.out > w;
        }
        verifies("one address alone does not get many", float(answers), 1, 40);
        const wire::Nonce mine{7, 7};
        std::vector<uint8_t> told;
        Host q(s, one, [&](const Address&, ByteView b) { told.assign(b.begin(), b.end()); });
        q.got(address(12, 1), Link::ask(mine), 5);
        const auto info = Link::info(told, mine);
        verifies("anybody may ask how it is", float(info && info->map == "Ascent" && info->places == 4 && info->password && info->protocol == wire::kProtocol), 1, 1);
    }

    std::printf("== one that asks without stopping ==\n");
    {
        int toOther = 0, toHome = 0, toCrowd = 0;
        const Address bad = address(66, 1), other = address(67, 1);
        Address home = address(1, 1);
        home.ip[12] = 127;
        Host q(s, one, [&](const Address& a, ByteView) { toOther += a == other, toHome += a == home; });
        double now = 10;
        for (int k = 0; k < 2048 * 20; k++) {
            now += 1. / 2048;
            q.got(bad, Link::ask({1}), now);
            if (k % 1024 == 0) q.got(other, Link::ask({2}), now), q.got(home, Link::ask({3}), now);
        }
        verifies("does not take the turn of another", float(toOther), 40, 40);
        verifies("   nor of this machine, which asks if all is well", float(toHome), 40, 40);
        // addresses that are not theirs, each one another
        toHome = 0;
        for (int k = 0; k < 2048 * 20; k++) {
            now += 1. / 2048;
            Address a = address(uint8_t(k), 7);
            a.ip[13] = uint8_t(k >> 8), a.ip[14] = uint8_t(k >> 16);
            q.got(a, Link::ask({1}), now);
            if (k % 1024 == 0) q.got(home, Link::ask({3}), now);
        }
        verifies("   even with the addresses of many", float(toHome), 40, 40);
        PacketWriter h = wire::open(wire::Hello);
        h.bytes(wire::Nonce{4}), h.u16(wire::kProtocol), h.fill(wire::kAsks);
        toOther = 0;
        for (int k = 0; k < 2048; k++) {
            Address a = address(uint8_t(k), 7);
            a.ip[13] = uint8_t(k >> 8);
            q.got(a, Link::ask({1}), now += 1. / 2048);
            if (k % 1024 == 0) q.got(other, h.b, now);
        }
        verifies("   and who wants to get in still does", float(toOther), 2, 2);
        Address six;
        six.ip[0] = 0x20, six.port = 5;
        Host v(s, one, [&](const Address&, ByteView) { toCrowd++; });
        for (int k = 0; k < 1000; k++) six.ip[15] = uint8_t(k), six.ip[14] = uint8_t(k >> 8), v.got(six, Link::ask({1}), 10 + k * .0001);
        verifies("a whole house of IPv6 is one", float(toCrowd), 1, 32);
    }

    std::printf("== packets of somebody else ==\n");
    {
        Net n(s, {one});
        auto& a = n.join(1, "Ana", "secret");
        n.run(1);
        std::vector<std::vector<uint8_t>> heard;
        n.run(.2f);
        for (const auto& g : n.going) if (g.up) heard.push_back(g.b);
        const uint32_t done = n.host.room().person(0).done;
        for (int k = 0; k < 200; k++) for (const auto& b : heard) n.host.got(address(99, 4000), b, n.now);
        verifies("the same bytes from another address do nothing", float(n.host.people()), 1, 1);
        std::mt19937 rng(3);
        int changed = 0;
        for (int k = 0; k < 5000; k++) {
            auto b = heard[rng() % heard.size()];
            b[9 + rng() % (b.size() - 9)] ^= uint8_t(1 + rng() % 255);
            const uint64_t before = n.host.room().tick();
            n.host.got(a.at, b, n.now);
            changed += n.host.room().tick() != before;
        }
        verifies("   nor with one of them changed", float(int(n.host.room().person(0).done - done) + changed), 0, 0);
        n.run(.5f);
        verifies("   and who was playing goes on", float(a.link->state() == Link::In), 1, 1);
        // the game does not believe the network either
        for (int k = 0; k < 20000; k++) {
            std::vector<uint8_t> b(rng() % 700);
            for (auto& v : b) v = uint8_t(rng());
            if (b.size() > 5) b[0] = 0x43, b[1] = 0x56, b[2] = 0x43, b[3] = 0x45, b[4] = uint8_t(k % 9);
            a.link->got(b, n.now);
        }
        verifies("   whatever comes in the name of the server", float(a.link->state() == Link::In), 1, 1);
        // a true tag over nonsense: of a server that is not good
        int bad = 0;
        for (int k = 0; k < 20000; k++) {
            std::vector<uint8_t> b(rng() % 400);
            for (auto& v : b) v = uint8_t(rng());
            PacketReader r{b};
            wire::Snapshot q;
            if (wire::read(r, q)) bad += q.others.size() > 255 || !std::isfinite(q.mine.pos.x);
            while (r.good && r.left()) wire::readEvent(r);
        }
        verifies("   and what it reads is always inside its limits", float(bad), 0, 0);
    }

    std::printf("== playing with a bad network ==\n");
    {
        HostSettings w;
        w.room.places = 8;
        w.room.goal = 100;
        Net n(w, {one});
        n.loses = .1f, n.repeats = .05f, n.delay = .04, n.wobbles = .03;
        auto& a = n.join(1, "Ana");
        auto& b = n.join(2, "Bia");
        n.run(3);
        verifies("both get in, with one packet in ten lost", float(n.host.people()), 2, 2);
        a.link->say("oi, tudo bem?\n");
        b.link->say("bora");
        for (int k = 0; k < 20; k++) a.link->say("spam");
        a.keys.forward = 1;
        int inARow = 0, behind = 0;
        size_t seen = 0;
        float biggest = 0;
        std::vector<std::string> chat;
        float wrong = 0;
        for (int k = 0; k < 400; k++) {
            a.keys.yaw += .03f;
            n.run(.05f);
            for (const auto& e : b.link->events)
                if (e.kind == wire::Event::Chat) chat.push_back(b.link->names()[e.who] + ": " + e.text);
            b.link->events.clear(), a.link->events.clear(), a.link->shots.clear(), b.link->shots.clear();
            behind = std::max(behind, int(a.link->unplayed().size()));
            seen = std::max(seen, a.link->last().others.size());
            biggest = std::max(biggest, float(a.link->last().others.size()));
            inARow = a.link->state() == Link::In ? inARow + 1 : 0;
            // where it will be, from the last snapshot and what was pressed after it, against where the server has it then
            if (k % 20 || !a.link->last().alive || a.link->last().wait > 0) continue;
        }
        verifies("they stay for 20 s", float(inARow), 400, 400);
        verifies("each line of chat comes once, in order", float(std::count(chat.begin(), chat.end(), "Ana: oi, tudo bem?") * 10 + std::count(chat.begin(), chat.end(), "Bia: bora")), 11, 11);
        verifies("the ping is the one of the network", a.link->lines().empty() ? 0 : float(a.link->lines()[size_t(a.link->place())].ping), 75, 180);
        verifies("what was not yet played is little", float(behind), 5, 45);
        verifies("   and everybody near is seen", float(seen), 2, 7);
        const double went = double(n.host.counts.bytesOut) * 8 / 1000 / 23 / 2;
        verifies("kbit/s to each one", float(went), 50, 400);
        (void)wrong;
    }

    std::printf("== what the game foresees ==\n");
    {
        HostSettings w;
        w.room.places = 2;
        w.room.bots = false;
        Net n(w, {one});
        n.delay = .05;
        auto& a = n.join(1, "Ana");
        n.run(8);
        MovementSettings mov;
        mov.weaponFactor = n.host.room().bots.statsOf(BotGun::Vandal).speed;
        float worst = 0;
        int times = 0;
        a.keys.forward = 1;
        for (int k = 0; k < 200; k++) {
            a.keys.yaw += .11f;
            a.keys.jump = k % 9 == 0;
            n.run(1 / 128.f + 1e-5f);
            a.keys.jump = false;
            n.run(.03f);
            Player p = a.link->last().mine;
            uint32_t last = a.link->last().done;
            for (const RoomInput& i : a.link->unplayed()) {
                Command c;
                c.forward = i.forward, c.side = i.side, c.yaw = i.yaw, c.jump = i.jump, c.crouch = i.crouch, c.walk = i.walk;
                const std::vector<OtherBody> none;
                stepMovement(p, c, mov, *one->world, kStep, &none);
                last = i.number;
            }
            // the same input, when the server plays it
            Net::Game& g = a;
            const RoomInput keys = g.keys;
            for (int q = 0; q < 60 && n.host.room().person(0).done < last; q++) n.run(1 / 128.f + 1e-5f);
            if (n.host.room().person(0).done == last) {
                const Vec3 d = n.host.room().bots.list[0].j.pos - p.pos;
                worst = std::max(worst, std::sqrt(dot(d, d)));
                times++;
            }
            g.keys = keys;
        }
        verifies("where it says it is, the server finds it there too (cm)", worst, 0, .5f);
        verifies("   every time", float(times), 150, 200);
    }

    std::printf("== the match as one person sees it ==\n");
    {
        HostSettings w;
        w.room.places = 8;
        w.room.goal = 100;
        w.room.rank = 5;
        std::mt19937 rng(8);
        struct Going { double at; bool up; std::vector<uint8_t> b; };
        std::vector<Going> going;
        double now = 50;
        const Address who = address(1, 5);
        const auto put = [&](bool up, ByteView b) { if (rng() % 100 >= 5) going.push_back({now + .02 + float(rng() % 100) / 10000, up, {b.begin(), b.end()}}); };
        Host host(w, one, [&](const Address&, ByteView b) { put(false, b); });
        OnlineMatch m(*one->world, [&](ByteView b) { put(true, b); });
        m.link.files = [&](const std::string&) { return std::optional<uint64_t>(77); };
        m.link.begin("Ana", "", now);
        Bots bots;
        bots.pilot = &m;
        bots.rules = Deathmatch::place().bots;
        bots.rules.living = Room::kMostPlaces;
        bots.rules.playerOut = true;
        bots.rules.respawn = 0;
        bots.reset(1);
        Player me;
        std::vector<std::array<std::pair<bool, Vec3>, 14>> was;
        float worst = 0, slipped = 0, seen = 0;
        int born = 0, bodies = 0, ghosts = 0, steps = 0;
        size_t deaths = 0;
        RoomInput keys;
        keys.forward = 1;
        for (int k = 0; k < 128 * 40; k++) {
            now += kStep;
            for (size_t i = 0; i < going.size();) {
                if (going[i].at > now) { i++; continue; }
                const Going g = std::move(going[i]);
                going.erase(going.begin() + std::ptrdiff_t(i));
                if (g.up) host.got(who, g.b, now);
                else m.link.got(g.b, now);
            }
            host.step(now);
            std::array<std::pair<bool, Vec3>, 14> all{};
            const Bots& real = host.room().bots;
            for (size_t i = 0; i < real.list.size(); i++) all[i] = {real.list[i].alive, real.list[i].j.pos};
            was.resize(host.room().tick() + 1);
            was[host.room().tick()] = all;
            m.update(now);
            if (!m.isIn()) continue;
            born += m.correct(me, bots);
            // who ran out of this floor, which has an end, falls for ever: at that speed one step is more than a meter
            if (k > 128 * 9 && me.pos.z > -200) slipped = std::max(slipped, std::sqrt(dot(m.slip, m.slip)));
            keys.yaw += .006f;
            keys.fire = k % 40 < 20;
            m.move(me, keys, bots);
            if (k % 2 == 0) m.link.flush(now);
            m.follow(bots);
            Player away;
            away.pos = {0, 0, -1e5f};
            bots.step(*one->world, away, {});
            for (const auto& e : m.happened) deaths += e.kind == wire::Event::Killed && e.other != m.me();
            m.happened.clear();
            const size_t t = m.link.sawTick;
            if (k < 128 * 8 || t >= was.size()) continue;
            for (size_t i = 0; i < bots.list.size(); i++) {
                const Bot& b = bots.list[i];
                bodies += !b.alive && b.exists;
                if (!b.alive) continue;
                steps++;
                if (!was[t][i].first) { ghosts++; continue; }
                const Vec3 d = b.j.pos - was[t][i].second;
                worst = std::max(worst, std::sqrt(dot(d, d)));
                seen++;
            }
        }
        verifies("it gets in and lives", float(born), 1, 60);
        verifies("the others are where they were (cm, the worst of all)", worst, 0, 45);
        verifies("   and many are seen", seen / (128 * 32), .5f, 7);
        verifies("nobody stands there after dying (%)", float(ghosts) * 100 / float(std::max(1, steps)), 0, 1);
        verifies("   who dies leaves a body", float(deaths > 3 && bodies > 100), 1, 1);
        verifies("the player is hardly ever corrected (cm)", slipped, 0, 75);
        verifies("the score comes", float(m.standings().size()), 8, 8);
    }

    std::printf("== one map after the other ==\n");
    {
        HostSettings w;
        w.room.places = 10;
        w.room.goal = 5;
        w.room.rank = 8;
        Net n(w, {one, two});
        auto& a = n.join(1, "Ana");
        int maps = 0;
        for (int k = 0; k < 1200 && maps < 3; k++) {
            n.run(.1f);
            for (const auto& e : a.link->events) maps += e.kind == wire::Event::NewMap;
            a.link->events.clear();
        }
        verifies("the next one begins, with the same people in it", float(maps >= 2 && n.host.people() == 1 && a.link->state() == Link::In), 1, 1);
    }

    std::printf("== who is behind the wall ==\n");
    {
        HostSettings w;
        w.room.places = 2;
        w.room.bots = false;
        Net n(w, {one});
        auto& a = n.join(1, "Ana");
        n.join(2, "Bia");
        n.run(7);
        auto& list = n.host.room().bots.list;
        list[0].j.pos = {-3000, 0, 0}, list[1].j.pos = {3000, 0, 0};
        n.run(2);
        verifies("is not even sent", float(a.link->last().others.size()), 0, 0);
        list[1].j.pos = {-1000, 0, 0};
        n.run(.3f);
        verifies("   and is, in the open", float(a.link->last().others.size()), 1, 1);
    }
    std::printf("== asking in the chat ==\n");
    {
        // what the server told this one since the last time
        const auto heard = [](Net::Game& g, const std::string& what) {
            bool found = false;
            for (const auto& e : g.link->events) found |= (e.kind == wire::Event::Notice || e.kind == wire::Event::Chat) && e.text.find(what) != std::string::npos;
            g.link->events.clear();
            return found;
        };
        HostSettings w;
        w.room.places = 10;
        Net n(w, {one, two});
        n.host.maps = {"Ascent", "Bind"};
        std::string picked;
        n.host.pick = [&](const std::string& m) { picked = m; };
        auto& a = n.join(1, "Ana");
        n.run(1);
        verifies("who gets in is told of .help", float(heard(a, ".help")), 1, 1);
        a.link->say(".help"), n.run(.5f);
        verifies("   which shows the commands", float(heard(a, ".kick")), 1, 1);
        a.link->say("... !?"), n.run(.5f);
        verifies("talk is still talk", float(heard(a, "... !?")), 1, 1);
        a.link->say(".map ../../etc"), n.run(1);
        verifies("only the maps of the list", float(picked.empty() && heard(a, "Which map?")), 1, 1);
        n.run(2);
        a.link->say(".map bind"), n.run(1);
        verifies("alone, the map is theirs", float(picked == "Bind" && n.host.stage().map == "Bind"), 1, 1);
        a.link->say(".kick 1"), n.run(1);
        verifies("nobody votes themselves out", float(n.host.people()), 1, 1);
        n.run(5);
        a.link->say(".modes"), n.run(1);
        verifies("the modes are told", float(heard(a, "snipers")), 1, 1);
        a.link->say(".mode chess"), n.run(1);
        verifies("   and there are no others", float(heard(a, "Which mode?")), 1, 1);
        a.link->say(".mode retake"), n.run(1);
        verifies("   no retake on a map without them", float(heard(a, "No retake") && std::string(modeOf(n.host.room().settings())) == "deathmatch"), 1, 1);
        a.link->say(".modo hs"), n.run(1);
        verifies("alone, the mode is theirs", float(std::string(modeOf(n.host.room().settings())) == "headshots" && n.host.stage().map == "Bind" && heard(a, "Only headshots")), 1, 1);
        n.run(5);
        a.link->say(".modo pistola"), n.run(6);
        verifies("   another by its name in Portuguese", float(std::string(modeOf(n.host.room().settings())) == "pistols" && heard(a, "Only pistols")), 1, 1);
        a.link->say(".mode deathmatch"), n.run(6);
        verifies("   and back", float(std::string(modeOf(n.host.room().settings())) == "deathmatch"), 1, 1);
        a.link->say(".bots off"), n.run(1);
        int bots = 0;
        n.run(5);
        for (const auto& b : n.host.room().bots.list) bots += b.alive;
        verifies("no bots, when it is asked for", float(bots), 0, 1);

        auto& b = n.join(2, "Bia");
        n.run(1);
        n.run(5), heard(a, ""), heard(b, "");
        a.link->say(".kick Bia"), n.run(1);
        verifies("two are too few to take one out", float(heard(a, "at least 3") && n.host.people() == 2), 1, 1);
        a.link->say(".skip"), n.run(1);
        verifies("of two, one is not enough", float(heard(b, "wants to") && n.host.stage().map == "Bind"), 1, 1);
        b.link->say(".map ascent"), n.run(.5f);
        verifies("   and there is one vote at a time", float(heard(b, "a vote already")), 1, 1);
        a.link->say(".yes"), n.run(1);
        verifies("   nobody votes twice", float(heard(a, "already voted") && n.host.stage().map == "Bind"), 1, 1);
        b.link->say(".sim"), n.run(1);
        verifies("   and both are", float(n.host.stage().map == "Ascent"), 1, 1);

        auto& c = n.join(3, "Bianca");
        auto& d = n.join(4, "Caio");
        n.run(6);
        heard(a, "");
        a.link->say(".kick bi"), n.run(1);
        verifies("a name of two people is of nobody", float(heard(a, "Who?")), 1, 1);
        a.link->say(".kick caio"), n.run(.5f);
        d.link->say(".no"), n.run(.5f);
        verifies("the one it is about does not vote", float(heard(d, "do not vote") && n.host.people() == 4), 1, 1);
        b.link->say(".yes"), n.run(1);
        verifies("60% of the others takes them out", float(d.link->state() == Link::Out && d.link->why() == wire::No::Kicked && n.host.people() == 3), 1, 1);
        auto& again = n.join(4, "Caio");
        n.run(1);
        verifies("   and they do not come back", float(again.link->why() == wire::No::Kicked), 1, 1);
        auto& other = n.join(5, "Caio");
        n.run(1);
        verifies("   but another one with that name does", float(other.link->state() == Link::In), 1, 1);
        n.run(5);
        c.link->say(".restart"), n.run(.5f);
        a.link->say(".no"), b.link->say(".no"), n.run(1);
        verifies("it does not pass when it no longer can", float(heard(c, "did not pass")), 1, 1);
        n.run(5);
        c.link->say(".skip"), n.run(1);
        verifies("   and who asked waits", float(heard(c, "Wait ")), 1, 1);
        a.link->say(".kick 4"), n.run(.5f);
        other.link->leave(), n.run(1);
        verifies("who leaves ends the vote about them", float(heard(a, "they left") && n.host.people() == 3), 1, 1);
        n.run(6);
        a.link->say(".skip"), n.run(32);
        verifies("nobody answers: it ends by itself", float(heard(a, "did not pass")), 1, 1);
        // nothing that is written stops it
        std::mt19937 rng(4);
        const std::string words[]{".kick", ".map", ".bots", ".yes", ".no", ".skip", ".help", ".players", ".", "!", "/"};
        for (int k = 0; k < 200; k++) {
            std::string t = words[rng() % 11] + " ";
            for (unsigned q = rng() % 60; q; q--) t += char(rng());
            n.games[rng() % 3]->link->say(t), n.run(.3f);
        }
        verifies("nothing that is written stops it", float(n.host.people()), 1, 10);
    }
    std::printf("== who only watches ==\n");
    {
        HostSettings w;
        w.room.places = 2;
        w.watchers = 2;
        w.room.goal = 12;
        Net n(w, {one});
        auto& eye = n.join(20, "Eye", "", true);
        n.run(4);
        const uint32_t was = eye.link->last().tick;
        n.run(1);
        verifies("gets in without taking a place", float(eye.link->state() == Link::In && wire::isWatcher(eye.link->place()) && n.host.people() == 0 && n.host.watchers() == 1), 1, 1);
        verifies("   and the match of the bots goes on for them", float(eye.link->last().tick - was), 120, 136);
        verifies("   they see everybody, and their life", float(eye.link->last().others.size() == 2 && eye.link->last().lives.size() == n.host.room().bots.list.size() && eye.link->last().lives[0] > 0), 1, 1);
        eye.keys.fire = eye.keys.jump = true, eye.keys.forward = 1;
        auto &p = n.join(21, "Pia"), &q = n.join(22, "Quim");
        n.run(2);
        verifies("both places are still of who plays", float(p.link->state() == Link::In && q.link->state() == Link::In && n.host.people() == 2), 1, 1);
        verifies("   who are not told the life of the others", float(p.link->last().lives.size() + q.link->last().lives.size()), 0, 0);
        verifies("   and one more does not get in", float([&] { auto& r = n.join(23, "Rui"); n.run(2); return r.link->state() == Link::Out && r.link->why() == wire::No::Full; }()), 1, 1);
        auto& other = n.join(24, "Olho", "", true);
        n.run(1);
        verifies("a second one watches", float(n.host.watchers()), 2, 2);
        verifies("   and a third one does not", float([&] { auto& r = n.join(25, "Tres", "", true); n.run(2); return r.link->state() == Link::Out && r.link->why() == wire::No::Full; }()), 1, 1);
        const auto heard = [](Net::Game& g, const std::string& what) {
            return float(std::count_if(g.link->events.begin(), g.link->events.end(), [&](const wire::Event& e) { return e.kind == wire::Event::Chat && e.text == what; }));
        };
        eye.link->say("he is behind the box");
        eye.link->say("and for the team", true);
        p.link->say("hello");
        n.run(2);
        verifies("what they say is for who watches", heard(other, "he is behind the box"), 1, 1);
        verifies("   and never for who plays", heard(p, "he is behind the box") + heard(q, "he is behind the box") + heard(p, "and for the team") + heard(q, "and for the team"), 0, 0);
        verifies("   they read what is said to all", heard(eye, "hello"), 1, 1);
        eye.link->say(".restart");
        n.run(1);
        verifies("   and they do not call votes", float(std::any_of(p.link->events.begin(), p.link->events.end(), [](const wire::Event& e) { return e.text.find("wants to") != std::string::npos; })), 0, 0);
        eye.link->leave(), other.link->leave();
        n.run(1);
        verifies("   and leave without taking anybody out", float(n.host.watchers() == 0 && n.host.people() == 2), 1, 1);
    }
    {
        HostSettings w;
        w.room.places = 2;
        w.watchDelay = 3;
        Net n(w, {one});
        auto& p = n.join(31, "Pia");
        auto& eye = n.join(32, "Eye", "", true);
        n.run(1.5f);
        verifies("with a delay nothing is seen before its time", float(eye.link->state() == Link::In && eye.link->last().others.empty()), 1, 1);
        n.run(5);
        verifies("   and then what there was 3 s ago", float(p.link->last().tick - eye.link->last().tick) / 128, 2.9f, 3.1f);
        verifies("   with everybody in it", float(eye.link->last().others.size()), 1, 2);
    }

    std::printf("== a retake of a server ==\n");
    {
        auto made = std::make_shared<Stage>(*one);
        DrillPlan keep;
        keep.site = "A", keep.defense = true, keep.start = {2900, 2000, 0};
        keep.spike = SpikeSpot{{1500, 1200, 0}, 0, 45};
        for (const Vec3& p : {Vec3{900, 1700, 0}, {500, 1500, 0}, {1000, 600, 0}, {1500, 2100, 0}, {700, 2200, 0}}) {
            DrillSpot q;
            q.pos = p;
            keep.spots.push_back(q);
        }
        made->retakes.push_back(keep);
        for (const Vec3& p : {Vec3{2900, -1800, 0}, {2900, -500, 0}, {1500, -2200, 0}, {300, -2200, 0}, {300, -1200, 0}}) {
            DrillPlan q;
            q.site = "A", q.start = p, q.spots = keep.spots;
            made->retakes.push_back(q);
        }
        HostSettings w;
        w.room.places = 10;
        w.room.bots = false;
        w.room.retake = true;
        Net n(w, {made});
        auto &a = n.join(1, "Ana"), &b = n.join(2, "Bia"), &c = n.join(3, "Caio"), &d = n.join(4, "Duda");
        n.run(2);
        const RetakeMatch& m = *n.host.room().retake();
        verifies("the game is told about the spike and the rounds", float(a.link->last().retake && a.link->last().retake->round == m.round() && a.link->last().retake->living == 15), 1, 1);
        const auto mates = [&](const Net::Game& x, const Net::Game& y) { return RetakeMatch::sideOf(size_t(x.link->place())) == RetakeMatch::sideOf(size_t(y.link->place())); };
        Net::Game& mate = mates(a, b) ? b : mates(a, c) ? c : d;
        Net::Game& foe = &mate == &b ? c : b;
        verifies("two on each side", float(mates(a, mate) && !mates(a, foe)), 1, 1);
        const auto reads = [](Net::Game& g, const std::string& what) {
            int found = 0;
            for (const auto& e : std::exchange(g.link->events, {})) found += e.kind == wire::Event::Chat && e.text == what ? 1 + e.flags : 0;
            return found;
        };
        a.link->say("behind the box", true);
        n.run(1);
        verifies("what is said to the side is read by it", float(reads(mate, "behind the box")), 2, 2);
        verifies("   and only by it", float(reads(foe, "behind the box")), 0, 0);
        a.link->say("good luck");
        n.run(1);
        verifies("   and the rest, by everybody", float(reads(foe, "good luck")), 1, 1);
        while (m.wait() > 0) n.run(.1f);
        auto& list = n.host.room().bots.list;
        const auto at = [&](const Net::Game& g) -> Bot& { return list[size_t(g.link->place())]; };
        const auto shown = [&](const Net::Game& g, const Net::Game& other) {
            return std::any_of(g.link->last().others.begin(), g.link->last().others.end(), [&](const wire::Other& o) { return o.place == other.link->place(); });
        };
        for (auto* g : {&a, &b, &c, &d}) at(*g).j.pos = {3000, mates(a, *g) ? 2000.f : -2000.f, 0};
        at(mate).j.pos = {-3000, 2000, 0}, at(foe).j.pos = {-3000, -2000, 0};
        n.run(1.5f);
        verifies("one of the same side is sent from behind a wall", float(shown(a, mate)), 1, 1);
        verifies("   and one of the other side is not", float(shown(a, foe)), 0, 0);
        at(mate).j.pos = {3000, 1700, 0};
        n.run(1);
        Hit h;
        h.found = true, h.damage = 1000;
        n.host.room().bots.hitBy(foe.link->place(), size_t(a.link->place()), h, {1, 0, 0}, false);
        n.run(1.5f);
        verifies("who is dead does not see what none of them sees", float(!a.link->last().alive && !shown(a, foe) && shown(a, mate)), 1, 1);
    }

    std::printf("== somebody inside who lies ==\n");
    {
        // both sides of the way in, made by hand, to close with the right key what no game would say
        const auto between = [](wire::Nonce nonce, wire::Nonce cookie) { return wire::keys("", nonce, cookie); };
        HostSettings w;
        w.room.places = 4;
        std::vector<uint8_t> last;
        Host q(w, one, [&](const Address&, ByteView b) { last.assign(b.begin(), b.end()); });
        const Address who = address(9, 4000);
        const wire::Nonce nonce{1, 2, 3};
        double t = 50;
        PacketWriter hello = wire::open(wire::Hello);
        hello.bytes(nonce), hello.u16(wire::kProtocol), hello.fill(wire::kAsks);
        q.got(who, hello.b, t);
        PacketReader r{last};
        r.p = 5;
        wire::Nonce cookie, back;
        r.bytes(back);
        const uint32_t time = r.u32();
        r.bytes(cookie);
        PacketWriter in = wire::open(wire::Join);
        in.bytes(nonce), in.u32(time), in.bytes(cookie), in.bytes(wire::proof("", nonce, cookie)), in.u64(one->files), in.text("Eve"), in.fill(wire::kAsks);
        q.got(who, in.b, t);
        q.step(t);
        verifies("gets in like the others", float(q.people()), 1, 1);
        r = {last};
        r.p = 5;
        const uint32_t id = r.u32();
        const wire::Keys k = between(nonce, cookie);
        std::mt19937 rng(3);
        bool finite = true;
        float fastest = 0;
        for (uint32_t i = 1; i < 6000; i++) {
            t += kStep;
            PacketWriter p = wire::open(wire::ToServer, id, i);
            if (i % 3) {
                const size_t size = rng() % 400;
                for (size_t z = 0; z < size; z++) p.u8(rng() % 4 ? rng() : rng() % 2 * 255);
            } else {
                // the right shape, with what no keys and no mouse can do
                p.u32(rng()), p.u16(rng()), p.u8(16);
                for (uint32_t z = 0; z < 16; z++) {
                    RoomInput x;
                    x.number = i * 16 + z, x.sawTick = rng(), x.life = q.room().person(0).life, x.forward = 1.27f, x.side = -1.27f, x.buys = int(rng() % 256) - 128;
                    x.yaw = float(int(rng())) / 1e7f, x.pitch = float(int(rng())) / 1e8f, x.jump = x.fire = x.use = true;
                    wire::write(p, x);
                }
                p.u16(0);
            }
            q.got(who, wire::close(std::move(p), k.up), t);
            const Vec3 was = q.room().bots.list.empty() ? Vec3{} : q.room().bots.list[0].j.pos;
            const bool lives = !q.room().bots.list.empty() && q.room().bots.list[0].alive;
            q.step(t);
            const Bot& b = q.room().bots.list[0];
            finite &= std::isfinite(b.j.pos.x) && std::isfinite(b.yaw);
            if (lives && b.alive) fastest = std::max(fastest, std::hypot(b.j.pos.x - was.x, b.j.pos.y - was.y) / kStep);
        }
        verifies("the match goes on whatever they send", float(finite && q.people() <= 1), 1, 1);
        verifies("   and they never run faster than anybody (cm/s)", fastest, 0, 700);
    }
    {
        // a server that says anything to who plays in it
        std::vector<uint8_t> sent;
        OnlineMatch m(*one->world, [&](ByteView b) { sent.assign(b.begin(), b.end()); });
        m.link.files = [](const std::string&) { return std::optional<uint64_t>(1); };
        double t = 10;
        m.link.begin("Ana", "", t);
        PacketReader r{sent};
        r.p = 5;
        wire::Nonce nonce, cookie{7};
        r.bytes(nonce);
        PacketWriter c = wire::open(wire::Challenge);
        c.bytes(nonce), c.u32(1), c.bytes(cookie), c.u64(1), c.text("Ascent");
        m.link.got(c.b, t);
        const wire::Keys k = wire::keys("", nonce, cookie);
        Bots bots;
        bots.pilot = &m;
        bots.rules = Deathmatch::place().bots;
        bots.rules.living = Room::kMostPlaces, bots.rules.playerOut = true, bots.rules.respawn = 0;
        bots.reset(1);
        Player me;
        std::mt19937 rng(4);
        uint16_t event = 0;
        for (uint32_t i = 1; i < 4000; i++) {
            t += kStep;
            wire::Snapshot s;
            s.tick = i, s.clock = i * 8, s.alive = rng() % 8, s.life = uint8_t(i / 200), s.gun = uint8_t(rng() % kBotGuns), s.health = 100;
            s.left = float(int(rng())), s.wait = float(int(rng())) / 1e8f;
            s.mine.pos = {float(int(rng())) / 1e3f, 0, 0}, s.mine.vel = {float(int(rng())), 0, float(int(rng()))};
            for (uint32_t z = 0; z < rng() % 30; z++) s.others.push_back({uint8_t(rng() % Room::kMostPlaces), uint8_t(rng() % kBotGuns), true, false, false, false, {float(int(rng())) / 1e3f, 0, 0}, {}, 0, 0, 196});
            for (uint32_t z = 0; z < 12; z++) s.shots.push_back({uint16_t(i * 12 + z), uint8_t(rng() % Room::kMostPlaces), 1, {}, {1, 0, 0}, 100, true});
            wire::Snapshot::Retake k2;
            k2.round = uint8_t(rng()), k2.won[0] = uint8_t(rng()), k2.end = uint8_t(rng() % 4), k2.state = uint8_t(rng() % 3), k2.holder = uint8_t(rng()), k2.living = uint16_t(rng()), k2.left = float(rng() % 99);
            if (rng() % 2) s.retake = k2;
            PacketWriter p = wire::open(wire::ToGame, 5, i);
            p.u8(rng() % Room::kMostPlaces);
            wire::write(p, s);
            p.u8(4);
            for (int z = 0; z < 4; z++) {
                wire::Event e;
                e.kind = z ? wire::Event::Kind(rng() % 9) : wire::Event::Killed;
                e.who = uint8_t(rng()), e.other = uint8_t(rng() % 20), e.gun = uint8_t(rng()), e.flags = uint8_t(rng());
                if (!++event) event = 1;
                p.u16(event), wire::write(p, e);
            }
            m.link.got(wire::close(std::move(p), k.down), t);
            m.update(t);
            if (!m.isIn()) continue;
            m.correct(me, bots);
            m.move(me, {}, bots);
            m.follow(bots);
            Player away;
            away.pos = {0, 0, -1e5f};
            bots.step(*one->world, away, {});
            (void)m.news(), (void)m.score(), (void)m.mayDefuse(me), (void)m.standings();
            m.calls.clear(), m.happened.clear();
            bots.shots.clear(), bots.steps.clear();
        }
        verifies("a server that lies does not take the game down", float(m.isIn()), 1, 1);
        verifies("   nor fills it", float(m.link.shots.size()), 1, 300);
    }
    {
        // a file of a map that was cut or changed
        const auto file = std::filesystem::temp_directory_path() / "valengine-net-test.stage";
        std::string why;
        verifies("a map is read as it was written", float(writeStage(*one, file) && readStage(file, why)), 1, 1);
        std::vector<char> whole(size_t(std::filesystem::file_size(file)));
        std::ifstream(file, std::ios::binary).read(whole.data(), std::streamsize(whole.size()));
        std::mt19937 rng(6);
        int refused = 0;
        for (int i = 0; i < 300; i++) {
            auto bad = whole;
            if (i % 2) bad.resize(rng() % bad.size());
            else for (int z = 0; z < 6; z++) bad[rng() % bad.size()] = char(rng());
            std::ofstream(file, std::ios::binary).write(bad.data(), std::streamsize(bad.size()));
            refused += !readStage(file, why);
        }
        std::error_code e;
        std::filesystem::remove(file, e);
        verifies("   and one that was broken stops nothing", float(refused), 150, 300);
    }
    std::printf("%s\n", failures ? "FAILED" : "all good");
    return failures != 0;
}
