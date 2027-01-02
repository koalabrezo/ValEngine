// Writing and reading what goes in a packet, little end first. Reading never leaves the packet: past its end everything is zero and good is false.
#pragma once
#include "engine/physics/collision.h"
#include <bit>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <span>
#include <string>
#include <vector>

struct PacketWriter {
    std::vector<uint8_t> b;
    void u8(uint32_t v) { b.push_back(uint8_t(v)); }
    void u16(uint32_t v) { u8(v), u8(v >> 8); }
    void u32(uint32_t v) { u16(v), u16(v >> 16); }
    void u64(uint64_t v) { u32(uint32_t(v)), u32(uint32_t(v >> 32)); }
    void f32(float v) { u32(std::bit_cast<uint32_t>(v)); }
    void bytes(std::span<const uint8_t> v) { b.insert(b.end(), v.begin(), v.end()); }
    void text(const std::string& s) {
        const size_t n = std::min<size_t>(s.size(), 255);
        u8(uint32_t(n));
        b.insert(b.end(), s.begin(), s.begin() + std::ptrdiff_t(n));
    }
    void vec(const Vec3& v) { f32(v.x), f32(v.y), f32(v.z); }
    // places to a sixteenth of a centimeter, up to 5 km
    void place(const Vec3& v) {
        for (const float q : {v.x, v.y, v.z}) {
            const auto n = uint32_t(int32_t(std::lround(std::clamp(q, -500000.f, 500000.f) * 16)));
            u16(n), u8(n >> 16);
        }
    }
    void speed(const Vec3& v) { for (const float q : {v.x, v.y, v.z}) u16(uint16_t(int16_t(std::lround(std::clamp(q, -32000.f, 32000.f))))); }
    void angle(float r) { u16(uint16_t(int32_t(std::lround(std::remainder(r, 6.2831853f) * (32768 / 3.14159265f))))); }
    void fill(size_t until) { if (b.size() < until) b.resize(until); }
};

struct PacketReader {
    std::span<const uint8_t> b;
    size_t p = 0;
    bool good = true;
    size_t left() const { return b.size() - p; }
    uint32_t u8() {
        if (p >= b.size()) return good = false, 0;
        return b[p++];
    }
    uint32_t u16() { const uint32_t a = u8(); return a | u8() << 8; }
    uint32_t u32() { const uint32_t a = u16(); return a | u16() << 16; }
    uint64_t u64() { const uint64_t a = u32(); return a | uint64_t(u32()) << 32; }
    float f32() {  // what is not a number is not good
        const float v = std::bit_cast<float>(u32());
        if (std::isfinite(v)) return v;
        return good = false, 0.f;
    }
    void bytes(std::span<uint8_t> to) {
        if (left() < to.size()) { good = false; p = b.size(); std::fill(to.begin(), to.end(), uint8_t(0)); return; }
        std::memcpy(to.data(), b.data() + p, to.size());
        p += to.size();
    }
    std::string text() {
        const size_t n = u8();
        if (left() < n) { good = false; return {}; }
        std::string s(reinterpret_cast<const char*>(b.data()) + p, n);
        p += n;
        return s;
    }
    Vec3 vec() { const float x = f32(), y = f32(), z = f32(); return {x, y, z}; }
    float coordinate() { uint32_t n = u16(); n |= u8() << 16; return float(int32_t(n << 8) >> 8) / 16; }
    Vec3 place() { const float x = coordinate(), y = coordinate(), z = coordinate(); return {x, y, z}; }
    Vec3 speed() { const auto one = [&] { return float(int16_t(u16())); }; const float x = one(), y = one(), z = one(); return {x, y, z}; }
    float angle() { return float(int16_t(u16())) * (3.14159265f / 32768); }
};
