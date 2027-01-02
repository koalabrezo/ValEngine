// The rooms over a bad connection: nothing that matters is lost, and the others move smoothly.
#include "net/motion_buffer.h"
#include "net/reliable.h"
#include "net/session.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <random>
#include <thread>

static int failures = 0;

static void verifies(const char* name, double v, double lo, double hi) {
    const bool ok = v >= lo && v <= hi;
    std::printf("%s %-52s %.3f (expected %.3f to %.3f)\n", ok ? "ok   " : "FAIL", name, v, lo, hi);
    failures += !ok;
}

static void reliable() {
    std::mt19937 rng(5);
    std::uniform_real_distribution<double> u(0, 1);
    net::ReliableChannel from, to;
    struct Flying { double at; bool ack; net::ReliableChannel::Frame frame; net::ReliableChannel::Ack said; };
    std::vector<Flying> air;
    int sent = 0, got = 0, wrong = 0;
    double slowest = 0;
    std::vector<double> when;
    for (double t = 0; t < 30; t += 1. / 128) {
        if (sent < 1000 && u(rng) < .5) {
            from.send({uint8_t(sent), uint8_t(sent >> 8)});
            when.push_back(t);
            sent++;
        }
        // 20 % lost, 5 % twice, 20 to 60 ms of way: they also overtake each other
        auto put = [&](Flying f) { for (int n = u(rng) < .2 ? 0 : u(rng) < .05 ? 2 : 1; n > 0; n--) { f.at = t + .02 + .04 * u(rng); air.push_back(f); } };
        for (auto& f : from.due(t, .08)) put({0, false, f, {}});
        bool owes = false;
        for (size_t i = 0; i < air.size();) {
            if (air[i].at > t) { i++; continue; }
            Flying f = air[i];
            air.erase(air.begin() + long(i));
            if (f.ack) { from.confirmed(f.said); continue; }
            owes = true;
            for (const auto& b : to.receive(f.frame.seq, f.frame.bytes)) {
                wrong += b.size() != 2 || (b[0] | b[1] << 8) != got;
                slowest = std::max(slowest, t - when[size_t(got)]);
                got++;
            }
        }
        if (owes) put({0, true, {}, to.ack()});
    }
    verifies("messages sent with 20 % of loss", sent, 1000, 1000);
    verifies("messages that arrived", got, 1000, 1000);
    verifies("out of order or repeated", wrong, 0, 0);
    verifies("nothing left waiting", double(from.waiting()), 0, 0);
    verifies("slowest one, seconds", slowest, .02, .9);
}

// Runs in a circle; how far the shown movement is from a smooth one.
static void motion(const char* name, double jitter, double loss, double mostDelay, double mostJerk) {
    std::mt19937 rng(9);
    std::uniform_real_distribution<double> u(0, 1);
    net::MotionBuffer buffer;
    struct Flying { double at; net::PlayerStatePkt s; };
    std::vector<Flying> air;
    constexpr double kTheirs = 1234.5, kSpeed = 675, kRadius = 600;
    auto truth = [&](double t) {
        net::PlayerStatePkt s;
        const double a = t * kSpeed / kRadius;
        s.px = float(kRadius * std::cos(a)); s.py = float(kRadius * std::sin(a));
        s.vx = float(-kSpeed * std::sin(a)); s.vy = float(kSpeed * std::cos(a));
        s.yaw = float(std::remainder(a, 6.283185307));
        s.flags = net::kFlagAlive | net::kFlagGround;
        return s;
    };
    uint32_t seq = 0;
    double nextSend = 0, worst = 0, angle = 0, before = 0;
    net::PlayerStatePkt last;
    bool had = false;
    for (double t = 0; t < 20; t += 1. / 240) {
        for (; nextSend <= t; nextSend += 1. / 128) {
            auto s = truth(nextSend);
            s.seq = ++seq;
            s.stamp = uint32_t((nextSend + kTheirs) / net::kStampUnit);
            if (u(rng) >= loss) air.push_back({nextSend + .03 + jitter * u(rng), s});
        }
        std::sort(air.begin(), air.end(), [](const Flying& a, const Flying& b) { return a.at < b.at; });
        while (!air.empty() && air.front().at <= t) {
            buffer.push(air.front().s, t);
            air.erase(air.begin());
        }
        net::PlayerStatePkt s;
        if (!buffer.sample(t, s)) continue;
        if (had && t > 2) {
            const double moved = std::hypot(s.px - last.px, s.py - last.py);
            worst = std::max(worst, std::fabs(moved * 240 - kSpeed) / kSpeed);
            angle = std::max(angle, std::fabs(std::remainder(double(s.yaw - last.yaw), 6.283185307)));
        }
        last = s;
        had = true;
        before = t;
    }
    (void)before;
    std::printf("--- %s\n", name);
    verifies("delay added, ms", buffer.delay() * 1000, 5, mostDelay);
    verifies("worst change of speed between two frames", worst, 0, mostJerk);
    verifies("worst turn in one frame, radians", angle, 0, .02);
}

static void rooms() {
    net::Session host, one, two;
    std::string error;
    constexpr uint16_t kPort = 43817;
    verifies("the room opens", host.host(kPort, "Ascent", "Host", "Wushu", error, net::Access::Loopback), 1, 1);
    const std::string where = "127.0.0.1:" + std::to_string(kPort);
    one.join(where, "One", "Breach", error);
    two.join(where, "Two", "Sarge", error);
    int shots = 0, lines = 0, left = 0;
    double t = 100;  // the three clocks may start anywhere
    auto run = [&](double seconds) {
        for (const double until = t + seconds; t < until; t += .004) {
            net::PlayerStatePkt s;
            s.flags = net::kFlagAlive | net::kFlagGround;
            s.life = 150;
            s.px = 10; s.yaw = .5f; s.pitch = .25f;
            host.poll(t, s);
            s.px = float((t - 100) * 500); s.vx = 500;
            one.poll(t + 7, s);
            s.px = 30; s.vx = 0; s.yaw = -1;
            two.poll(t + 900, s);
            for (const auto& e : host.takeEvents()) shots += e.kind == net::RoomEvent::Kind::Shot;
            for (const auto& e : one.takeEvents()) lines += e.kind == net::RoomEvent::Kind::Chat && e.text == "hello";
            for (const auto& e : two.takeEvents()) {
                shots += e.kind == net::RoomEvent::Kind::Shot;
                left += e.kind == net::RoomEvent::Kind::Notice && e.text.find("left") != std::string::npos;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
    };
    run(1);
    verifies("players for the host", double(host.playerCount()), 3, 3);
    verifies("players for a guest", double(one.playerCount()), 3, 3);
    const auto seen = two.remotePlayers(t + 900);
    for (const auto& p : seen) {
        if (p.name == "One") {
            verifies("the agent each one chose", p.agent == "Breach", 1, 1);
            verifies("how high it aims", p.state.pitch, .249, .251);
            verifies("behind, between two guests, cm", (t - 100) * 500 - p.state.px, -10, 30);
        } else verifies("the host too", p.name == "Host" && p.agent == "Wushu" && p.hasState, 1, 1);
    }
    for (int i = 0; i < 100; i++) one.sendShot({});
    two.sendChat("hello");
    one.setAgent("Hunter");
    run(1.5);
    verifies("shots, for the host and the other guest", shots, 200, 200);
    verifies("the chat", lines, 1, 1);
    for (const auto& p : two.remotePlayers()) if (p.name == "One") verifies("a new agent is known", p.agent == "Hunter", 1, 1);
    verifies("ping here, ms", one.pingMs(), 1, 20);
    one.leave();
    run(.5);
    verifies("who leaves is gone for everybody", double(host.playerCount() + two.playerCount()), 4, 4);
    verifies("and it is said", left, 1, 1);
    host.leave();
    run(.1);
    verifies("without the host there is no room", two.active(), 0, 0);
}

static void versions() {
    auto old = net::writeJoinRequest({"Old", "Wushu"});
    old[2] = 1;
    net::PacketHeader h;
    verifies("an older game is not understood", net::parseHeader(old.data(), old.size(), h), 0, 0);
    verifies("but it is recognized", net::otherVersion(old.data(), old.size()), 1, 1);
    const auto inner = net::writeChatMsg({1, "a", "b"});
    const auto nested = net::writeReliable({1, net::writeReliable({2, inner})});
    net::ReliablePkt p;
    verifies("a message inside a message inside another", net::readReliable(nested.data(), nested.size(), p), 0, 0);
}

int main() {
    reliable();
    motion("steady connection", .001, 0, 14, .1);
    motion("usual connection: 8 ms of jitter, 1 % lost", .008, .01, 30, .15);
    motion("bad connection: 30 ms of jitter, 5 % lost", .03, .05, 75, .8);
    versions();
    rooms();
    std::printf(failures ? "%d FAILURES\n" : "net_link_tests: OK\n", failures);
    return failures ? 1 : 0;
}
