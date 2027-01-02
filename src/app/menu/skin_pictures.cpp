#include "app/menu/skin_pictures.h"
#include "engine/core/file_reader.h"
#include <algorithm>
#include <array>
#include <fstream>

namespace {
    using Pixel = std::array<unsigned char, 4>;  // blue, green, red, alpha

    // One block of 4 x 4 of the formats 1 (BC1) and 3 (BC3).
    void openBlock(const unsigned char* b, int format, Pixel (&out)[16]) {
        const unsigned char* c = format == 3 ? b + 8 : b;
        const unsigned c0 = c[0] | c[1] << 8, c1 = c[2] | c[3] << 8;
        int p[4][4]{};
        const auto wide = [](unsigned v, int (&q)[4]) {
            q[0] = int(v & 31) * 255 / 31;
            q[1] = int(v >> 5 & 63) * 255 / 63;
            q[2] = int(v >> 11) * 255 / 31;
            q[3] = 255;
        };
        wide(c0, p[0]);
        wide(c1, p[1]);
        const bool four = c0 > c1 || format == 3;
        for (int k = 0; k < 3; k++) {
            p[2][k] = four ? (2 * p[0][k] + p[1][k]) / 3 : (p[0][k] + p[1][k]) / 2;
            p[3][k] = four ? (p[0][k] + 2 * p[1][k]) / 3 : 0;
        }
        p[2][3] = 255;
        p[3][3] = four ? 255 : 0;
        const unsigned places = c[4] | c[5] << 8 | c[6] << 16 | unsigned(c[7]) << 24;
        for (int i = 0; i < 16; i++)
            for (int k = 0; k < 4; k++) out[i][size_t(k)] = static_cast<unsigned char>(p[places >> 2 * i & 3][k]);
        if (format != 3) return;
        int a[8]{b[0], b[1]};
        for (int k = 1; k < 7; k++) a[k + 1] = a[0] > a[1] ? ((7 - k) * a[0] + k * a[1]) / 7 : k < 5 ? ((5 - k) * a[0] + k * a[1]) / 5 : k == 5 ? 0 : 255;
        unsigned long long bits = 0;
        for (int k = 0; k < 6; k++) bits |= static_cast<unsigned long long>(b[2 + k]) << 8 * k;
        for (int i = 0; i < 16; i++) out[i][3] = static_cast<unsigned char>(a[bits >> 3 * i & 7]);
    }

    // The game keeps these pictures in a single size: the smaller ones are made here, or the thin lines would flicker in the small tiles.
    void addSmaller(TextureCpu& t) {
        while (std::max(t.w >> t.mips.size(), t.h >> t.mips.size()) > 8) {
            const std::vector<unsigned char>& big = t.mips.back();
            const int n = int(t.mips.size()), bw = std::max(1, t.w >> (n - 1)), bh = std::max(1, t.h >> (n - 1));
            const int w = std::max(1, t.w >> n), h = std::max(1, t.h >> n);
            std::vector<unsigned char> half(size_t(w) * size_t(h) * 4);
            for (int y = 0; y < h; y++)
                for (int x = 0; x < w; x++) {
                    int sum[4]{};
                    for (int k = 0; k < 4; k++) {
                        const auto* p = (&big[(size_t(std::min(2 * y + k / 2, bh - 1)) * size_t(bw)
                            + size_t(std::min(2 * x + k % 2, bw - 1))) * 4]);
                        for (int q = 0; q < 3; q++) sum[q] += p[q] * p[3];  // what is not seen has no color to give
                        sum[3] += p[3];
                    }
                    unsigned char* p = &half[(size_t(y) * size_t(w) + size_t(x)) * 4];
                    for (int q = 0; q < 3; q++) p[q] = static_cast<unsigned char>(sum[3] ? sum[q] / sum[3] : 0);
                    p[3] = static_cast<unsigned char>(sum[3] / 4);
                }
            t.mips.push_back(std::move(half));
        }
    }
}

std::filesystem::path SkinPictures::file(const std::filesystem::path& folder, const std::string& weapon) { return folder / (weapon + ".icons"); }

void SkinPictures::init(ID3D11Device* d, const std::filesystem::path& folder) {
    d_ = d;
    folder_ = folder;
    weapons_.clear();
    behind_.clear();
}

const HudImage* SkinPictures::of(const std::string& weapon, const std::string& color) { return find(weapon, color); }
const HudImage* SkinPictures::square(const std::string& weapon, const std::string& color) { return find(weapon, "#" + color); }

const HudImage* SkinPictures::wallpaper(const std::string& color) {
    const HudImage* image = find(kWallpapers, color);
    if (!image || (!behind_.empty() && behind_.back() == color)) return image;
    std::erase(behind_, color);
    behind_.push_back(color);
    if (behind_.size() > 4) {
        Entry& oldest = weapons_[kWallpapers].entries[behind_.front()];
        oldest.read = false;
        oldest.image = {};
        behind_.erase(behind_.begin());
    }
    return image;
}

const HudImage* SkinPictures::find(const std::string& weapon, const std::string& name) try {
    if (!d_) return nullptr;
    const auto [i, isNew] = weapons_.try_emplace(weapon);
    Weapon& w = i->second;
    if (isNew) {
        w.file = file(folder_, weapon);
        std::ifstream f(w.file, std::ios::binary);
        FileReader l;
        l.b.resize(1 << 20);  // the list is much smaller than this
        f.read(l.b.data(), std::streamsize(l.b.size()));
        l.b.resize(size_t(f.gcount()));
        char mark[4];
        l.copy(mark, 4);
        if (std::memcmp(mark, kVersion, 4)) return nullptr;
        std::map<std::string, Entry> entries;
        for (int n = l.one<int>(); n-- > 0;) {
            const std::string key = l.text();
            Entry& e = entries[key];
            e.format = l.one<int>();
            e.w = l.one<int>();
            e.h = l.one<int>();
            e.from = l.one<long long>();
            e.bytes = l.one<int>();
        }
        w.start = (long long)(l.p);
        w.entries = std::move(entries);
    }
    const auto at = w.entries.find(name);
    if (at == w.entries.end()) return nullptr;
    Entry& e = at->second;
    if (e.read) return e.image.view ? &e.image : nullptr;
    e.read = true;
    if (e.w <= 0 || e.h <= 0 || e.w > 8192 || e.h > 8192 || e.bytes <= 0 || e.bytes > 1 << 26) return nullptr;
    std::vector<unsigned char> raw(size_t(e.bytes));
    std::ifstream f(w.file, std::ios::binary);
    f.seekg(w.start + e.from);
    if (!f.read(reinterpret_cast<char*>(raw.data()), e.bytes)) return nullptr;
    TextureCpu t;
    t.format = e.format;
    t.w = e.w;
    t.h = e.h;
    t.srgb = 0;
    const size_t across = size_t(e.w + 3) / 4, down = size_t(e.h + 3) / 4, block = e.format == 1 ? 8 : 16;
    if (e.format == 87 ? raw.size() < size_t(e.w) * size_t(e.h) * 4 : raw.size() < across * down * block) return nullptr;
    if (e.format == 1 || e.format == 3) {
        std::vector<unsigned char> open(size_t(e.w) * size_t(e.h) * 4);
        Pixel p[16];
        for (size_t by = 0; by < down; by++)
            for (size_t bx = 0; bx < across; bx++) {
                openBlock(&raw[(by * across + bx) * block], e.format, p);
                for (size_t k = 0; k < 16; k++)
                    if (const size_t x = bx * 4 + k % 4, y = by * 4 + k / 4; x < size_t(e.w) && y < size_t(e.h))
                        std::memcpy(&open[(y * size_t(e.w) + x) * 4], p[k].data(), 4);
            }
        raw = std::move(open);
        t.format = 87;
    }
    t.mips.push_back(std::move(raw));
    if (t.format == 87) addSmaller(t);
    e.image.view = createTextures(d_.Get(), {t})[0];
    e.image.w = float(e.w);
    e.image.h = float(e.h);
    return &e.image;
} catch (const std::exception&) {
    return nullptr;
}
