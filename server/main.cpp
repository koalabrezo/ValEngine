// The dedicated server: reads how it is to be from the environment, and the maps from a folder, and plays.
//   valengine-server            runs it. What the environment does not say is looked for in server.env, in the same folder
//   valengine-server --health   whether the one in this machine answers (for the container)
//   valengine-server --check    reads every map and says what is in it
#include "game/drills/walker.h"
#include "game/modes/ranks.h"
#include "net/guest.h"
#include "net/host.h"
#include "net/socket.h"
#include <algorithm>
#include <atomic>
#include <chrono>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <future>
#include <random>
#include <thread>

namespace {
    std::atomic<bool> stops = false;
    void onSignal(int) { stops = true; }

    std::string env(const char* name, const char* otherwise = "") {
        const char* v = std::getenv(name);
        return v && *v ? v : otherwise;
    }
    // Lines of NAME=value. What the environment already has goes first.
    void readSettings(const std::filesystem::path& file) {
        std::ifstream f(file);
        for (std::string line; std::getline(f, line);) {
            if (line.starts_with("\xef\xbb\xbf")) line.erase(0, 3);
            while (!line.empty() && (line.back() == '\r' || line.back() == ' ' || line.back() == '\t')) line.pop_back();
            const size_t at = line.find('=');
            if (line.empty() || line[0] == '#' || at == std::string::npos || at == 0) continue;
            const std::string name = line.substr(0, at), value = line.substr(at + 1);
            if (name.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZ_") != std::string::npos || !env(name.c_str()).empty()) continue;
#ifdef _WIN32
            _putenv_s(name.c_str(), value.c_str());
#else
            setenv(name.c_str(), value.c_str(), 1);
#endif
        }
    }
    int number(const char* name, int otherwise, int least, int most) {
        const std::string s = env(name);
        if (s.empty()) return otherwise;
        char* end = nullptr;
        const long v = std::strtol(s.c_str(), &end, 10);
        if (*end || v < least || v > most) {
            std::printf("%s=%s is not a number from %d to %d: %d stays\n", name, s.c_str(), least, most, otherwise);
            return otherwise;
        }
        return int(v);
    }
    bool yes(const char* name, bool otherwise) {
        const std::string s = env(name);
        return s.empty() ? otherwise : s == "1" || s == "true" || s == "on" || s == "yes";
    }
    bool same(const std::string& a, const std::string& b) {
        return std::equal(a.begin(), a.end(), b.begin(), b.end(), [](char x, char y) { return std::tolower(uint8_t(x)) == std::tolower(uint8_t(y)); });
    }
    std::vector<std::string> parts(const std::string& s) {
        std::vector<std::string> r(1);
        for (const char c : s) {
            if (c == ',') r.emplace_back();
            else if (c != ' ' || !r.back().empty()) r.back() += c;
        }
        std::erase(r, "");
        return r;
    }
    double now() {
        static const auto first = std::chrono::steady_clock::now();
        return 1000 + std::chrono::duration<double>(std::chrono::steady_clock::now() - first).count();
    }

    // Seconds this thread really worked; where it cannot be told, the time of the clock.
    double cpuTime() {
#ifdef CLOCK_THREAD_CPUTIME_ID
        timespec t{};
        if (clock_gettime(CLOCK_THREAD_CPUTIME_ID, &t) == 0) return double(t.tv_sec) + double(t.tv_nsec) / 1e9;
#endif
        return now();
    }

    int health(uint16_t port) {
        UdpSocket s;
        const auto at = findAddress("127.0.0.1", port);
        if (!at || !s.open(0)) return 1;
        wire::Nonce n;
        randomBytes(n);
        uint8_t b[1500];
        for (int k = 0; k < 4; k++) {
            s.send(*at, Link::ask(n));
            s.wait(500);
            Address from;
            while (const size_t size = s.receive(from, b))
                if (Link::info({b, size}, n)) return 0;
        }
        return 1;
    }
}

int main(int argc, char** argv) try {
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    std::error_code e;
    const std::filesystem::path here = std::filesystem::absolute(argc ? argv[0] : "", e).parent_path();
    readSettings(here / "server.env");
#ifdef _WIN32
    const std::string dataHere = (here / "data").string(), drillsHere = (here / "drills").string();
#else
    const std::string dataHere = "/data", drillsHere = "/drills";
#endif
    const auto port = uint16_t(number("PORT", 27015, 1, 65535));
    const std::string what = argc > 1 ? argv[1] : "";
    if (what == "--health") return health(port);

    const std::filesystem::path data = env("DATA_DIR", dataHere.c_str());
    std::vector<std::filesystem::path> maps;
    const auto wanted = parts(env("MAPS"));
    for (const auto& f : std::filesystem::directory_iterator(data, e))
        if (f.path().extension() == ".stage") {
            const std::string name = f.path().stem().string();
            if (wanted.empty() || std::any_of(wanted.begin(), wanted.end(), [&](const std::string& w) { return same(w, name); })) maps.push_back(f.path());
        }
    std::sort(maps.begin(), maps.end());
    const auto stats = readStats(data / "WeaponStats.txt");
    if (maps.empty() || stats.empty()) {
        std::printf("There are no maps in %s%s. In a computer with the game, run  ValEngine.exe --server-data <folder>  and put what it writes there.\n",
            data.string().c_str(), stats.empty() && !maps.empty() ? " (WeaponStats.txt is missing)" : "");
        return 2;
    }
    const uint64_t numbers = statsNumber(data / "WeaponStats.txt");
    // The places of a retake come from the drills, that whoever hosts has in this folder
    const std::string mode = env("MODE", "deathmatch");
    HostSettings h;
    if (!setMode(h.room, mode)) std::printf("MODE=%s is not one of them (deathmatch, headshots, snipers, pistols, retake): deathmatch stays\n", mode.c_str());
    if (const auto some = parts(env("MODES")); !some.empty()) {
        h.modes.clear();
        for (const std::string& m : some)
            if (RoomSettings any; setMode(any, m)) h.modes.push_back(m);
            else std::printf("MODES: there is no %s\n", m.c_str());
    }
    const bool retake = h.room.retake;
    std::map<std::string, std::vector<DrillPlan>> drills;
    if (retake || std::find(h.modes.begin(), h.modes.end(), "retake") != h.modes.end())
        for (const auto& f : std::filesystem::directory_iterator(env("DRILLS_DIR", drillsHere.c_str()), e))
            if (DrillPlan p; f.path().extension() == ".drill" && loadPlan(p, f.path())) drills[p.map].push_back(std::move(p));
    if (retake) {
        std::erase_if(maps, [&](const std::filesystem::path& f) { return !RetakeRounds(drills[f.stem().string()]).any(); });
        if (maps.empty()) {
            std::printf("No map here has retakes: the drills are looked for in %s\n", env("DRILLS_DIR", drillsHere.c_str()).c_str());
            return 2;
        }
    }
    const auto open = [&](const std::filesystem::path& f) -> std::shared_ptr<const Stage> {
        std::string why;
        const double from = now();
        auto s = readStage(f, why);
        if (!s) {
            std::printf("%s was left out: %s\n", f.filename().string().c_str(), why.c_str());
            return nullptr;
        }
        findWays(*s);
        if (const auto i = drills.find(s->map); i != drills.end()) {
            s->retakes = i->second;
            onlyReachable(s->retakes, *s->ways);
        }
        std::printf("%s read in %.1f s: %zu triangles, %zu starts, %zu places to walk\n", s->map.c_str(), now() - from, s->world->triangles(), s->starts.size(), s->ways->size());
        return s;
    };
    if (what == "--check") {
        int bad = 0;
        for (const auto& f : maps) bad += !open(f);
        std::printf("weapons: %zu, number %llx\n", stats.size(), static_cast<unsigned long long>(numbers));
        return bad ? 1 : 0;
    }

    h.name = env("SERVER_NAME", "ValEngine");
    h.password = env("PASSWORD");
    h.room.places = number("MAX_PLAYERS", 10, 1, Room::kMostPlaces);
    h.room.bots = yes("BOTS", true);
    h.room.rank = number("BOTS_RANK", 7, 0, int(kRanks.size()) - 1);
    h.room.goal = number("KILLS_TO_WIN", Deathmatch::kGoal, Deathmatch::kLeastGoal, Deathmatch::kMostGoal);
    h.room.mostRewind = float(number("MAX_REWIND", 200, 0, 400)) / 1000;
    h.portuguese = env("LANGUAGE").starts_with("pt");
    h.updates = number("UPDATE_RATE", 64, 10, 128);
    h.mostKbps = number("MAX_RATE_KBPS", 512, 64, 4096);
    h.mostPing = number("MAX_PING", 0, 0, 2000);
    h.perAddress = number("MAX_PER_ADDRESS", 4, 1, 64);
    h.watchers = number("SPECTATORS", 2, 0, wire::kMostWatchers);
    h.watchDelay = float(number("SPECTATOR_DELAY", 0, 0, 60));
    std::mt19937 rng(std::random_device{}());
    h.seed = rng();
    std::shuffle(maps.begin(), maps.end(), rng);

    // The next map is read while this one is played.
    size_t at = 0;
    std::shared_ptr<const Stage> first;
    for (size_t k = 0; k < maps.size() && !first; k++) first = open(maps[at++ % maps.size()]);
    if (!first) return 2;
    std::future<std::shared_ptr<const Stage>> reading;
    std::optional<std::filesystem::path> picked;  // by who plays: it goes before the others
    const auto readNext = [&] { reading = std::async(std::launch::async, [&open, f = maps[at++ % maps.size()]] { return open(f); }); };

    UdpSocket socket;
    if (!socket.open(port)) {
        std::printf("The port %u (UDP) could not be opened\n", port);
        return 1;
    }
    std::signal(SIGINT, onSignal);
    std::signal(SIGTERM, onSignal);
    Host host(h, first, [&](const Address& to, ByteView b) { socket.send(to, b); });
    host.log = [](const std::string& s) { std::printf("%s\n", s.c_str()); };
    host.arm(stats);
    first.reset();
    if (maps.size() > 1) readNext();
    std::shared_ptr<const Stage> after;
    bool tried = false;
    for (const auto& f : maps) host.maps.push_back(f.stem().string());
    std::sort(host.maps.begin(), host.maps.end());
    host.pick = [&](const std::string& map) {
        for (const auto& f : maps)
            if (f.stem().string() == map) picked = f, tried = false;
    };
    host.next = [&]() -> std::shared_ptr<const Stage> {
        if (maps.size() == 1) return host.shared();
        if (picked) {
            // one that is being read cannot be stopped without waiting for it
            const std::string name = picked->stem().string();
            if (name == host.stage().map) { picked.reset(); return host.shared(); }
            if (!after && reading.valid()) {
                if (reading.wait_for(std::chrono::seconds(0)) != std::future_status::ready) return nullptr;
                after = reading.get();
            }
            if (!after || after->map != name) {
                if (std::exchange(tried, true)) { picked.reset(); after.reset(); readNext(); return nullptr; }  // it could not be read: another one
                after.reset();
                reading = std::async(std::launch::async, [&open, f = *picked] { return open(f); });
                return nullptr;
            }
            picked.reset();
        }
        if (!after && reading.valid() && reading.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
            after = reading.get();
            if (!after) readNext();
        }
        if (!after) return nullptr;
        auto s = std::exchange(after, nullptr);
        readNext();
        return s;
    };
    std::printf("%s is open at the port %u (UDP): %s, %d places and %d to watch, bots %s, %s\n", h.name.c_str(), port, modeOf(h.room), host.room().places(), h.watchers, h.room.bots ? kRanks[size_t(h.room.rank)].name : "off",
        h.password.empty() ? "with no password" : "with a password");

    double due = now(), told = due, spent = 0, worst = 0, worstWorked = 0;
    std::vector<float> each;  // ms of each step since the last line
    uint64_t steps = 0, late = 0;
    std::vector<uint8_t> b(wire::kMostBytes);
    while (!stops) {
        Address from;
        // what comes does not hold the match back, however much it is
        for (int k = 0; k < 2000; k++) {
            const size_t n = socket.receive(from, b);
            if (!n) break;
            host.got(from, {b.data(), n}, now());
        }
        double t = now();
        if (t < due) {
            if (host.isEmpty()) socket.wait(int((due - t) * 1000) + 1);
            else if (due - t > .0015) socket.wait(1);
            else std::this_thread::sleep_for(std::chrono::duration<double>(due - t));
            continue;
        }
        // an empty server hardly works: nobody sees the bots
        due += !host.isEmpty() ? kStep : .25;
        if (t - due > .25) due = t, late++;
        const double worked = cpuTime();
        host.step(t);
        const double took = now() - t;
        spent += took, steps++;
        each.push_back(float(took * 1000));
        if (took > worst) worst = took, worstWorked = cpuTime() - worked;
        if (t - told >= 60) {
            if (!host.isEmpty()) {
                const auto above = [&](double ms) { return int(std::count_if(each.begin(), each.end(), [&](float x) { return x > ms; })); };
                const auto p99 = each.begin() + std::ptrdiff_t(each.size() * 99 / 100);
                std::nth_element(each.begin(), p99, each.end());
                // the worst with little work in it: the machine was busy with others, and it was not the match
                std::printf("%d people, %d watch; step %.2f ms on average, %.2f for 99%%, %.2f the worst (%.2f of work), %d above %.1f and %d above %.1f of %zu, %llu stops; in %llu kB, out %llu kB, %llu refused\n",
                    host.people(), host.watchers(), spent / double(steps) * 1000, *p99, worst * 1000, worstWorked * 1000, above(kStep * 1000), kStep * 1000, above(kStep * 2000), kStep * 2000, each.size(), static_cast<unsigned long long>(late), static_cast<unsigned long long>(host.counts.bytesIn / 1000),
                    static_cast<unsigned long long>(host.counts.bytesOut / 1000), static_cast<unsigned long long>(host.counts.refused));
            }
            each.clear();
            told = t, worst = worstWorked = spent = 0, steps = late = 0;
            host.counts = {};
        }
    }
    host.close();
    std::printf("closed\n");
    return 0;
} catch (const std::exception& e) {
    std::printf("It stopped: %s\n", e.what());
    return 1;
}
