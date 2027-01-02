#include "net/server_list.h"
#include "net/guest.h"
#include <algorithm>
#include <chrono>
#include <fstream>

namespace {
    constexpr double kEvery = 2, kLost = 5;  // seconds
    constexpr size_t kMostAddress = 128;

    double seconds() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }

    std::string cleanAddress(const std::string& s) {
        std::string r;
        for (const char c : s)
            if (c > 32 && c < 127) r += c;
        return r.size() <= kMostAddress ? r : "";
    }
}

void ServerList::read(const std::filesystem::path& file) {
    file_ = file;
    std::ifstream f(file);
    for (std::string line; std::getline(f, line) && servers.size() < kMost;) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.starts_with("name ")) player = wire::cleanText(line.substr(5), 20);
        else if (line.starts_with("server ")) add(line.substr(7));
    }
}

void ServerList::keep() const {
    if (file_.empty()) return;
    std::ofstream f(file_);
    if (!player.empty()) f << "name " << player << '\n';
    for (const Server& s : servers)
        if (s.own) f << "server " << s.address << '\n';
}

bool ServerList::add(const std::string& text, bool own) {
    Server s;
    s.address = cleanAddress(text);
    s.own = own;
    if (s.address.empty() || servers.size() >= kMost || std::any_of(servers.begin(), servers.end(), [&](const Server& o) { return o.address == s.address; })) return false;
    // the system may take seconds to say where a name is
    s.finding = std::async(std::launch::async, [a = s.address] { return findAddress(a, kPort); }).share();
    servers.push_back(std::move(s));
    return true;
}

void ServerList::remove(size_t which) {
    if (which < servers.size()) servers.erase(servers.begin() + std::ptrdiff_t(which));
}

void ServerList::rest() {
    hears_ = {};
    socket_.close();
    answers_.clear();
}

void ServerList::update() {
    if (!socket_.isOpen()) {
        if (!socket_.open(0)) return;
        hears_ = std::jthread([this](std::stop_token stop) {
            std::array<uint8_t, 2048> b;
            while (!stop.stop_requested()) {
                socket_.wait(50);
                Address from;
                while (const size_t n = socket_.receive(from, b)) {
                    const std::lock_guard l(lock_);
                    if (answers_.size() < 1024) answers_.push_back({from, {b.begin(), b.begin() + std::ptrdiff_t(n)}, seconds()});
                }
            }
        });
    }
    const double now = seconds();
    for (Server& s : servers) {
        if (s.finding.valid() && s.finding.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
            s.at = s.finding.get();
            s.finding = {};
            s.lost = !s.at;
        }
        if (!s.at || now - s.askedAt < kEvery) continue;
        if (s.askedAt > 0 && now - s.answeredAt > kLost) s.lost = true, s.info.reset();
        randomBytes(s.nonce);
        s.askedAt = seconds();
        socket_.send(*s.at, Link::ask(s.nonce));
    }
    std::vector<Answer> came;
    {
        const std::lock_guard l(lock_);
        came.swap(answers_);
    }
    for (const Answer& a : came)
        for (Server& s : servers) {
            if (!s.at || *s.at != a.from || s.answeredAt >= s.askedAt) continue;
            const auto i = Link::info(a.bytes, s.nonce);
            if (!i) continue;
            const int ping = int((a.at - s.askedAt) * 1000 + .5);
            s.ping = s.info ? std::min(ping, (s.ping * 3 + ping + 3) / 4) : ping;
            s.info = i;
            s.answeredAt = a.at;
            s.lost = false;
            break;
        }
}
