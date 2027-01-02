#include "net/reliable.h"
#include <algorithm>
#include <utility>

namespace net {

void ReliableChannel::send(Bytes bytes) {
    if (out_.size() < kMostWaiting) out_.push_back({nextOut_++, std::move(bytes)});
}

std::vector<ReliableChannel::Frame> ReliableChannel::due(double now, double roundTrip) {
    const double again = std::clamp(roundTrip * 1.25 + .01, .03, .3);
    std::vector<Frame> r;
    for (size_t i = 0; i < out_.size() && i < kWindow; i++) {
        Waiting& w = out_[i];
        if (w.arrived || (w.sent >= 0 && now - w.sent < again)) continue;
        w.sent = now;
        r.push_back({w.seq, w.bytes});
    }
    return r;
}

void ReliableChannel::confirmed(const Ack& ack) {
    if (ack.next > nextOut_) return;  // never sent: not for us
    for (Waiting& w : out_) {
        if (w.seq < ack.next) w.arrived = true;
        else if (const uint32_t ahead = w.seq - ack.next; ahead >= 1 && ahead <= 32 && (ack.later >> (ahead - 1) & 1)) w.arrived = true;
    }
    while (!out_.empty() && out_.front().arrived) out_.pop_front();
}

std::vector<ReliableChannel::Bytes> ReliableChannel::receive(uint32_t seq, Bytes bytes) {
    std::vector<Bytes> r;
    if (seq < nextIn_ || seq - nextIn_ > kWindow) return r;
    early_.emplace(seq, std::move(bytes));
    for (auto it = early_.find(nextIn_); it != early_.end(); it = early_.find(nextIn_)) {
        r.push_back(std::move(it->second));
        early_.erase(it);
        nextIn_++;
    }
    return r;
}

ReliableChannel::Ack ReliableChannel::ack() const {
    Ack a{nextIn_, 0};
    for (const auto& [seq, bytes] : early_)
        if (const uint32_t ahead = seq - nextIn_; ahead >= 1 && ahead <= 32) a.later |= 1u << (ahead - 1);
    return a;
}

}  // namespace net
