// The game on the other side of a server, without the socket: it gets in, sends the keys and keeps what the server tells.
#pragma once
#include "net/wire.h"
#include <deque>
#include <functional>
#include <optional>

class Link {
public:
    enum State { Off, Asking, Joining, In, Out };
    using Send = std::function<void(ByteView)>;
    explicit Link(Send send) : send_(std::move(send)) {}
    void begin(const std::string& name, const std::string& password, double now, bool watches = false);
    // Of the map of the server, once it is known: what this game has of it. Empty: it does not have it.
    std::function<std::optional<uint64_t>(const std::string& map)> files;
    void got(ByteView packet, double now);
    void update(double now);  // once per frame: asks again what was lost
    void press(RoomInput input);  // once per step; its number, life and step of the others are filled here
    void flush(double now);  // sends what was pressed; once or twice per frame
    void say(const std::string& text, bool team = false);
    void leave();

    State state() const { return state_; }
    wire::No why() const { return why_; }
    int place() const { return place_; }
    bool watches() const { return watches_; }  // does not play
    const std::string& map() const { return map_; }
    const std::vector<std::string>& names() const { return names_; }  // of each place; empty: a bot
    const std::vector<wire::Line>& lines() const { return lines_; }
    const wire::Snapshot& last() const { return last_; }
    const std::deque<RoomInput>& unplayed() const { return sent_; }  // pressed, and not yet in last()
    std::vector<wire::Event> events;  // whoever reads them empties it
    std::vector<wire::Shot> shots;
    uint32_t sawTick = 0;  // the step of the others that is on the screen
    bool fresh = false;  // another snapshot came; whoever reads it clears this

    static std::vector<uint8_t> ask(const wire::Nonce& nonce);  // how is that server
    static std::optional<wire::ServerInfo> info(ByteView packet, const wire::Nonce& nonce);
private:
    void hello();
    void join();
    Send send_;
    State state_ = Off;
    wire::No why_ = wire::No::None;
    std::string name_, password_, map_;
    wire::Nonce nonce_{}, cookie_{};
    uint32_t cookieTime_ = 0;
    uint64_t files_ = 0;
    wire::Keys keys_;
    wire::Window window_;
    uint32_t id_ = 0, number_ = 0, pressed_ = 0;
    int place_ = -1;
    bool watches_ = false;
    double tried_ = 0, heard_ = 0, began_ = 0, clockAt_ = 0;
    uint32_t clock_ = 0;
    uint16_t event_ = 0, lastShot_ = 0;
    std::deque<RoomInput> sent_;
    std::deque<std::pair<std::string, bool>> said_;
    uint16_t saying_ = 0;
    std::vector<std::string> names_ = std::vector<std::string>(size_t(wire::kFirstWatcher + wire::kMostWatchers));
    std::vector<wire::Line> lines_;
    wire::Snapshot last_;
};
