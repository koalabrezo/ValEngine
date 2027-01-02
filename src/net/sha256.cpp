#include "net/sha256.h"
#include <algorithm>
#include <bit>
#include <cstring>
#include <stdexcept>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <bcrypt.h>
#pragma comment(lib, "bcrypt")
#else
#include <sys/random.h>
#endif

namespace {
    constexpr uint32_t kRounds[64]{0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5, 0xd807aa98, 0x12835b01,
        0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174, 0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa,
        0x5cb0a9dc, 0x76f988da, 0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967, 0x27b70a85, 0x2e1b2138,
        0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85, 0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624,
        0xf40e3585, 0x106aa070, 0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3, 0x748f82ee, 0x78a5636f,
        0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2};
}

void Sha256::block(const uint8_t* p) {
    uint32_t w[64];
    for (int i = 0; i < 16; i++) w[i] = uint32_t(p[i * 4]) << 24 | uint32_t(p[i * 4 + 1]) << 16 | uint32_t(p[i * 4 + 2]) << 8 | p[i * 4 + 3];
    for (int i = 16; i < 64; i++)
        w[i] = w[i - 16] + w[i - 7] + (std::rotr(w[i - 15], 7) ^ std::rotr(w[i - 15], 18) ^ (w[i - 15] >> 3))
            + (std::rotr(w[i - 2], 17) ^ std::rotr(w[i - 2], 19) ^ (w[i - 2] >> 10));
    auto v = h_;
    for (int i = 0; i < 64; i++) {
        const uint32_t a = v[7] + (std::rotr(v[4], 6) ^ std::rotr(v[4], 11) ^ std::rotr(v[4], 25)) + ((v[4] & v[5]) ^ (~v[4] & v[6])) + kRounds[i] + w[i],
            b = (std::rotr(v[0], 2) ^ std::rotr(v[0], 13) ^ std::rotr(v[0], 22)) + ((v[0] & v[1]) ^ (v[0] & v[2]) ^ (v[1] & v[2]));
        v = {a + b, v[0], v[1], v[2], v[3] + a, v[4], v[5], v[6]};
    }
    for (size_t i = 0; i < 8; i++) h_[i] += v[i];
}

Sha256& Sha256::add(ByteView b) {
    total_ += b.size();
    while (!b.empty()) {
        const size_t n = std::min(b.size(), rest_.size() - held_);
        std::memcpy(rest_.data() + held_, b.data(), n);
        b = b.subspan(n);
        if ((held_ += n) == rest_.size()) block(rest_.data()), held_ = 0;
    }
    return *this;
}

Digest Sha256::end() {
    const uint64_t bits = total_ * 8;
    const uint8_t one = 0x80, zero = 0;
    add({&one, 1});
    while (held_ != 56) add({&zero, 1});
    uint8_t n[8];
    for (int i = 0; i < 8; i++) n[i] = uint8_t(bits >> (56 - 8 * i));
    add(n);
    Digest d;
    for (size_t i = 0; i < 32; i++) d[i] = uint8_t(h_[i / 4] >> (24 - 8 * (i % 4)));
    return d;
}

Digest hmac(ByteView key, std::initializer_list<ByteView> parts) {
    std::array<uint8_t, 64> in{}, out{};
    if (key.size() > 64) {
        const Digest d = Sha256().add(key).end();
        std::copy(d.begin(), d.end(), in.begin());
    } else std::copy(key.begin(), key.end(), in.begin());
    for (size_t i = 0; i < 64; i++) out[i] = in[i] ^ 0x5c, in[i] ^= 0x36;
    Sha256 a;
    a.add(in);
    for (const ByteView p : parts) a.add(p);
    const Digest inner = a.end();
    return Sha256().add(out).add(inner).end();
}

bool sameBytes(ByteView a, ByteView b) {
    if (a.size() != b.size()) return false;
    uint8_t d = 0;
    for (size_t i = 0; i < a.size(); i++) d |= a[i] ^ b[i];
    return d == 0;
}

void randomBytes(std::span<uint8_t> to) {
#ifdef _WIN32
    if (BCryptGenRandom(nullptr, to.data(), ULONG(to.size()), BCRYPT_USE_SYSTEM_PREFERRED_RNG) != 0) throw std::runtime_error("no random numbers");
#else
    for (size_t done = 0; done < to.size();) {
        const ssize_t n = getrandom(to.data() + done, to.size() - done, 0);
        if (n <= 0) throw std::runtime_error("no random numbers");
        done += size_t(n);
    }
#endif
}
