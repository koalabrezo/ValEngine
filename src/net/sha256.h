// SHA-256 and HMAC (FIPS 180-4, RFC 2104): what tells that a packet came from who knows the key.
#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

using Digest = std::array<uint8_t, 32>;
using ByteView = std::span<const uint8_t>;

class Sha256 {
public:
    Sha256& add(ByteView b);
    Digest end();
private:
    void block(const uint8_t* p);
    std::array<uint32_t, 8> h_{0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19};
    std::array<uint8_t, 64> rest_{};
    size_t held_ = 0;
    uint64_t total_ = 0;
};

Digest hmac(ByteView key, std::initializer_list<ByteView> parts);
bool sameBytes(ByteView a, ByteView b);  // in the same time, wherever they differ
void randomBytes(std::span<uint8_t> to);  // of the system; throws when there are none
