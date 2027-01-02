// Messages that must arrive: numbered, sent again until the other side confirms them, and delivered once and in order.
// No socket here, so the tests can lose, repeat and shuffle what goes through it.
#pragma once
#include <cstddef>
#include <cstdint>
#include <deque>
#include <map>
#include <vector>

namespace net {

class ReliableChannel {
public:
    using Bytes = std::vector<uint8_t>;
    struct Frame { uint32_t seq = 0; Bytes bytes; };
    struct Ack {
        uint32_t next = 0;  // everything before it arrived
        uint32_t later = 0;  // bit n: next + 1 + n arrived too
    };
    static constexpr size_t kWindow = 32;  // on their way at the same time
    static constexpr size_t kMostWaiting = 2048;

    void send(Bytes bytes);  // kept until confirmed
    std::vector<Frame> due(double now, double roundTrip);  // what to put on the wire now
    void confirmed(const Ack& ack);
    // One that arrived. Returns the ones that can be read now, in order.
    std::vector<Bytes> receive(uint32_t seq, Bytes bytes);
    Ack ack() const;
    size_t waiting() const { return out_.size(); }

private:
    struct Waiting { uint32_t seq; Bytes bytes; double sent = -1; bool arrived = false; };
    std::deque<Waiting> out_;
    std::map<uint32_t, Bytes> early_;
    uint32_t nextOut_ = 0, nextIn_ = 0;
};

}  // namespace net
