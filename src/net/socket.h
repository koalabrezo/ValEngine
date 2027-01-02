// A UDP socket that never waits.
#pragma once
#include "net/host.h"
#include <optional>
#include <string>

class UdpSocket {
public:
    UdpSocket() = default;
    ~UdpSocket();
    UdpSocket(const UdpSocket&) = delete;
    UdpSocket& operator=(const UdpSocket&) = delete;
    bool open(uint16_t port);  // IPv6 and IPv4 when there is IPv6; port 0: any
    void close();
    bool isOpen() const { return socket_ != kNone; }
    size_t receive(Address& from, std::span<uint8_t> to);  // 0: nothing came. Whatever is longer than to is thrown away
    void send(const Address& to, ByteView b);
    void wait(int milliseconds) const;  // until something comes
private:
    static constexpr intptr_t kNone = -1;
    intptr_t socket_ = kNone;
    bool six_ = false;
};

// name:port, [ipv6]:port or an address. Asks the system for the name: it may take seconds.
std::optional<Address> findAddress(const std::string& text, uint16_t otherwise);
