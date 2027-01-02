#include "net/socket.h"
#include <cstring>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#include <mstcpip.h>
#pragma comment(lib, "ws2_32")
#ifndef SIO_UDP_CONNRESET
#define SIO_UDP_CONNRESET _WSAIOW(IOC_VENDOR, 12)
#endif
using Length = int;
#else
#include <arpa/inet.h>
#include <fcntl.h>
#include <netdb.h>
#include <netinet/in.h>
#include <poll.h>
#include <sys/socket.h>
#include <unistd.h>
using Length = socklen_t;
#endif

namespace {
    bool start() {
#ifdef _WIN32
        static const bool ready = [] { WSADATA d; return WSAStartup(MAKEWORD(2, 2), &d) == 0; }();
        return ready;
#else
        return true;
#endif
    }

    Address addressOf(const sockaddr_storage& s) {
        Address a;
        if (s.ss_family == AF_INET) {
            sockaddr_in v;
            std::memcpy(&v, &s, sizeof v);
            a.ip[10] = a.ip[11] = 0xff;
            std::memcpy(a.ip.data() + 12, &v.sin_addr, 4);
            a.port = ntohs(v.sin_port);
        } else if (s.ss_family == AF_INET6) {
            sockaddr_in6 v;
            std::memcpy(&v, &s, sizeof v);
            std::memcpy(a.ip.data(), &v.sin6_addr, 16);
            a.port = ntohs(v.sin6_port);
        }
        return a;
    }
}

UdpSocket::~UdpSocket() { close(); }

void UdpSocket::close() {
    if (socket_ == kNone) return;
#ifdef _WIN32
    closesocket(SOCKET(socket_));
#else
    ::close(int(socket_));
#endif
    socket_ = kNone;
}

bool UdpSocket::open(uint16_t port) {
    close();
    if (!start()) return false;
    for (const bool six : {true, false}) {
        const auto s = ::socket(six ? AF_INET6 : AF_INET, SOCK_DGRAM, IPPROTO_UDP);
        if (intptr_t(s) == kNone) continue;
        socket_ = intptr_t(s);
        six_ = six;
        const int off = 0, room = 1 << 20;
        if (six) setsockopt(s, IPPROTO_IPV6, IPV6_V6ONLY, reinterpret_cast<const char*>(&off), sizeof off);
        setsockopt(s, SOL_SOCKET, SO_RCVBUF, reinterpret_cast<const char*>(&room), sizeof room);
        setsockopt(s, SOL_SOCKET, SO_SNDBUF, reinterpret_cast<const char*>(&room), sizeof room);
#ifdef _WIN32
        u_long on = 1;
        bool good = ioctlsocket(s, FIONBIO, &on) == 0;
        // who closed the game would otherwise make the next reading fail
        BOOL no = FALSE;
        DWORD n = 0;
        WSAIoctl(s, SIO_UDP_CONNRESET, &no, sizeof no, nullptr, 0, &n, nullptr, nullptr);
#else
        bool good = fcntl(s, F_SETFL, fcntl(s, F_GETFL, 0) | O_NONBLOCK) == 0;
#endif
        sockaddr_storage at{};
        Length size = 0;
        if (six) {
            sockaddr_in6 v{};
            v.sin6_family = AF_INET6;
            v.sin6_port = htons(port);
            std::memcpy(&at, &v, size = sizeof v);
        } else {
            sockaddr_in v{};
            v.sin_family = AF_INET;
            v.sin_port = htons(port);
            std::memcpy(&at, &v, size = sizeof v);
        }
        good = good && ::bind(s, reinterpret_cast<sockaddr*>(&at), size) == 0;
        if (good) return true;
        close();
    }
    return false;
}

size_t UdpSocket::receive(Address& from, std::span<uint8_t> to) {
    if (socket_ == kNone) return 0;
    for (int tries = 0; tries < 8; tries++) {
        sockaddr_storage at{};
        Length size = sizeof at;
#ifdef _WIN32
        const int n = recvfrom(SOCKET(socket_), reinterpret_cast<char*>(to.data()), int(to.size()), 0, reinterpret_cast<sockaddr*>(&at), &size);
        if (n < 0 && WSAGetLastError() != WSAEMSGSIZE) return 0;
#else
        const ssize_t n = recvfrom(int(socket_), to.data(), to.size(), MSG_TRUNC, reinterpret_cast<sockaddr*>(&at), &size);
        if (n < 0) return 0;
#endif
        if (n <= 0 || size_t(n) > to.size()) continue;
        from = addressOf(at);
        return size_t(n);
    }
    return 0;
}

void UdpSocket::send(const Address& to, ByteView b) {
    if (socket_ == kNone) return;
    sockaddr_storage at{};
    Length size = 0;
    const bool four = std::memcmp(to.ip.data(), "\0\0\0\0\0\0\0\0\0\0\xff\xff", 12) == 0;
    if (six_) {
        sockaddr_in6 v{};
        v.sin6_family = AF_INET6;
        v.sin6_port = htons(to.port);
        std::memcpy(&v.sin6_addr, to.ip.data(), 16);
        std::memcpy(&at, &v, size = sizeof v);
    } else if (four) {
        sockaddr_in v{};
        v.sin_family = AF_INET;
        v.sin_port = htons(to.port);
        std::memcpy(&v.sin_addr, to.ip.data() + 12, 4);
        std::memcpy(&at, &v, size = sizeof v);
    } else return;
#ifdef _WIN32
    sendto(SOCKET(socket_), reinterpret_cast<const char*>(b.data()), int(b.size()), 0, reinterpret_cast<sockaddr*>(&at), size);
#else
    (void)!sendto(int(socket_), b.data(), b.size(), 0, reinterpret_cast<sockaddr*>(&at), size);
#endif
}

void UdpSocket::wait(int ms) const {
#ifdef _WIN32
    WSAPOLLFD p{SOCKET(socket_), POLLRDNORM, 0};
    WSAPoll(&p, 1, ms);
#else
    pollfd p{int(socket_), POLLIN, 0};
    poll(&p, 1, ms);
#endif
}

std::optional<Address> findAddress(const std::string& text, uint16_t otherwise) {
    if (!start()) return {};
    std::string name = text, port = std::to_string(otherwise);
    if (!name.empty() && name[0] == '[') {
        const size_t end = name.find(']');
        if (end == std::string::npos) return {};
        if (end + 1 < name.size() && name[end + 1] == ':') port = name.substr(end + 2);
        name = name.substr(1, end - 1);
    } else if (const size_t c = name.find(':'); c != std::string::npos && name.find(':', c + 1) == std::string::npos) {
        port = name.substr(c + 1);
        name.resize(c);
    }
    if (name.empty() || name.size() > 253 || port.empty() || port.size() > 5 || port.find_first_not_of("0123456789") != std::string::npos) return {};
    const int n = std::stoi(port);
    if (n <= 0 || n > 65535) return {};
    addrinfo want{}, *all = nullptr;
    want.ai_family = AF_UNSPEC;
    want.ai_socktype = SOCK_DGRAM;
    if (getaddrinfo(name.c_str(), port.c_str(), &want, &all) != 0) return {};
    std::optional<Address> r;
    for (const bool six : {false, true})  // IPv4 first: more people have it
        for (const addrinfo* a = all; a && !r; a = a->ai_next)
            if (a->ai_family == (six ? AF_INET6 : AF_INET)) {
                sockaddr_storage s{};
                std::memcpy(&s, a->ai_addr, std::min(size_t(a->ai_addrlen), sizeof s));
                r = addressOf(s);
            }
    freeaddrinfo(all);
    return r;
}
