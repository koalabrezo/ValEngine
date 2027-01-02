#include "platform/mac/unpack.h"
#include <compression.h>
#include <cstdint>
#include <cstring>
#include <vector>

bool unpackMac(const unsigned char* from, size_t size, unsigned char* to, size_t whole) {
    return compression_decode_buffer(to, whole, from, size, nullptr, COMPRESSION_LZFSE) == whole;
}

bool unpackXpress(const unsigned char* from, size_t size, unsigned char* to, size_t whole) {
    constexpr int kSymbols = 512, kLongest = 15;
    constexpr size_t kPart = 65536;  // every one has its own table of codes
    size_t in = 0, out = 0;
    std::vector<uint16_t> table(size_t(1) << kLongest);
    while (out < whole) {
        if (size - in < 256 + 4) return false;
        unsigned char length[kSymbols];
        for (int i = 0; i < 256; i++) {
            length[i * 2] = from[in + size_t(i)] & 15;
            length[i * 2 + 1] = from[in + size_t(i)] >> 4;
        }
        in += 256;
        size_t filled = 0;
        for (int bits = 1; bits <= kLongest; bits++)
            for (int s = 0; s < kSymbols; s++)
                if (length[s] == bits) {
                    const size_t n = size_t(1) << (kLongest - bits);
                    if (filled + n > table.size()) return false;
                    for (size_t k = 0; k < n; k++) table[filled + k] = uint16_t(s);
                    filled += n;
                }
        if (filled != table.size()) return false;
        const auto two = [&]() -> uint32_t {
            const uint32_t v = in + 2 <= size ? uint32_t(from[in]) | uint32_t(from[in + 1]) << 8 : 0;
            in += 2;
            return v;
        };
        uint32_t next = two() << 16;
        next |= two();
        int extra = 16;
        const auto drop = [&](int bits) {
            next = bits ? next << bits : next;
            extra -= bits;
            if (extra < 0) {
                next |= two() << -extra;
                extra += 16;
            }
        };
        const size_t end = out + kPart < whole ? out + kPart : whole;
        while (out < end) {
            const int s = table[next >> (32 - kLongest)];
            drop(length[s]);
            if (s < 256) {
                to[out++] = static_cast<unsigned char>(s);
                continue;
            }
            size_t count = size_t(s - 256) & 15;
            const int far = (s - 256) >> 4;
            if (count == 15) {
                if (in >= size) return false;
                count = from[in++];
                if (count == 255) {
                    if (in + 2 > size) return false;
                    count = two();
                    if (!count) {
                        if (in + 4 > size) return false;
                        uint32_t n;
                        std::memcpy(&n, from + in, 4);
                        in += 4;
                        count = n;
                    }
                    if (count < 15) return false;
                    count -= 15;
                }
                count += 15;
            }
            count += 3;
            const size_t back = (size_t(1) << far) + (far ? next >> (32 - far) : 0);
            drop(far);
            if (back > out || count > whole - out) return false;
            for (; count; count--, out++) to[out] = to[out - back];
        }
        if (in > size + 2) return false;
    }
    return out == whole;
}

// 24 bytes: mark, size of the header, sum, algorithm, size of it all and size of each block. Then the blocks, with their size before.
bool unpackWindows(const unsigned char* from, size_t size, unsigned char* to, size_t whole) {
    uint32_t mark;
    uint16_t header;
    uint64_t all, block;
    if (size < 28) return false;
    std::memcpy(&mark, from, 4);
    std::memcpy(&header, from + 4, 2);
    std::memcpy(&all, from + 8, 8);
    std::memcpy(&block, from + 16, 8);
    if (mark != 0xC0E5510A || header < 24 || from[7] != 4 || all != whole || !block) return false;
    size_t in = header, out = 0;
    while (out < whole) {
        uint32_t packed;
        if (in + 4 > size) return false;
        std::memcpy(&packed, from + in, 4);
        in += 4;
        const size_t n = size_t(block < whole - out ? block : whole - out);
        if (packed > size - in) return false;
        if (packed == n) std::memcpy(to + out, from + in, n);
        else if (!unpackXpress(from + in, packed, to + out, n)) return false;
        in += packed;
        out += n;
    }
    return true;
}
