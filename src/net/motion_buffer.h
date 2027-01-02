// Turns the positions of another player, which arrive late and unevenly, into a smooth movement. It shows them a moment in the past,
// as short as the connection allows: a steady one costs about one packet of delay, and one that stutters a little more.
#pragma once
#include "net/protocol.h"
#include <deque>

namespace net {

class MotionBuffer {
public:
    void push(const PlayerStatePkt& state, double now);
    bool sample(double now, PlayerStatePkt& out);  // false: nothing arrived yet
    double delay() const { return delay_; }  // seconds between what arrives and what is shown
    const PlayerStatePkt* newest() const { return states_.empty() ? nullptr : &states_.back().state; }

private:
    struct Sample { double at; PlayerStatePkt state; };  // at: by the clock of who sent it
    std::deque<Sample> states_;
    double offset_ = 0;  // our clock minus theirs, by the fastest packets
    double late_ = 0, uneven_ = 0, interval_ = 1.0 / 128;
    double delay_ = .02, shown_ = -1e9, asked_ = -1;
};

}  // namespace net
