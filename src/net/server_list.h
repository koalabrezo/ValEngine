// The servers a person knows: how each one is now, and how far. Kept in a text file, one in each line, with the name the person plays with.
#pragma once
#include "net/socket.h"
#include <filesystem>
#include <future>
#include <mutex>
#include <thread>

class ServerList {
public:
    static constexpr uint16_t kPort = 27015;
    static constexpr size_t kMost = 200;
    struct Server {
        std::string address;  // as it was written
        std::optional<Address> at;
        std::optional<wire::ServerInfo> info;  // none: it did not answer yet
        int ping = 0;  // milliseconds; the best of the last answers
        bool lost = false;  // no answer, or no such name
        bool own = true;  // added by the person, who may take it away
        std::shared_future<std::optional<Address>> finding;
        wire::Nonce nonce{};
        double askedAt = -99, answeredAt = -99;
    };
    std::vector<Server> servers;
    std::string player;  // the name

    void read(const std::filesystem::path& file);
    void keep() const;
    bool add(const std::string& address, bool own = true);
    void remove(size_t which);
    void update();  // while the list is seen: asks, and reads the answers
    void rest();  // nobody looks at it
    ~ServerList() { rest(); }
private:
    struct Answer {
        Address from;
        std::vector<uint8_t> bytes;
        double at = 0;
    };
    std::filesystem::path file_;
    UdpSocket socket_;
    std::mutex lock_;
    std::vector<Answer> answers_;
    std::jthread hears_;  // a frame of the menu takes longer than the way to a near server
};
