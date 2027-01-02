#include "game/mods/mod_anim.h"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstring>
#include <fstream>
#include <sstream>
#include <string>
#include <system_error>

namespace {
    constexpr uintmax_t kMaxFileBytes = 50'000'000;
    constexpr int kMaxFrames = 100'000;
    constexpr Quat kIdentity{0.f, 0.f, 0.f, 1.f};

    template <typename T>
    T readAt(const char* base, size_t off) {
        T v{};
        std::memcpy(&v, base + off, sizeof(T));
        return v;
    }

    bool finiteVec(float x, float y, float z) {
        return std::isfinite(x) && std::isfinite(y) && std::isfinite(z);
    }

    bool finiteQuat(float x, float y, float z, float w) {
        return std::isfinite(x) && std::isfinite(y) && std::isfinite(z) && std::isfinite(w);
    }

    std::string lowerExt(const std::filesystem::path& file) {
        std::string ext = file.extension().string();
        for (char& c : ext) c = char(std::tolower(static_cast<unsigned char>(c)));
        return ext;
    }

    std::array<Quat, 66> identityFrame() {
        std::array<Quat, 66> f;
        f.fill(kIdentity);
        return f;
    }

    bool readFileBytes(const std::filesystem::path& file, std::vector<char>& buf) {
        std::error_code e;
        const auto sz = std::filesystem::file_size(file, e);
        if (e || sz < 1 || sz > kMaxFileBytes) return false;
        std::ifstream f(file, std::ios::binary);
        if (!f) return false;
        buf.resize(static_cast<size_t>(sz));
        return static_cast<bool>(f.read(buf.data(), std::streamsize(buf.size())));
    }

    struct SlotEntry {
        const char* name;
        int slot;
    };

    constexpr SlotEntry kBoneSlots[] = {
        {"Splitter", 0}, {"Pelvis", 0},
        {"Spine1", 3}, {"Spine2", 5}, {"Spine3", 6}, {"Spine4", 8},
        {"Neck", 9}, {"Head", 11},
        {"L_Clavicle", 12}, {"L_Shoulder", 13}, {"L_Elbow", 14}, {"L_Hand", 15},
        {"L_Thumb1", 16}, {"L_Thumb2", 17}, {"L_Thumb3", 18},
        {"L_Index1", 20}, {"L_Index2", 21}, {"L_Index3", 22},
        {"L_Middle1", 24}, {"L_Middle2", 25}, {"L_Middle3", 26},
        {"L_Ring1", 28}, {"L_Ring2", 29}, {"L_Ring3", 30},
        {"L_Pinky1", 32}, {"L_Pinky2", 33}, {"L_Pinky3", 34},
        {"L_Hip", 35}, {"L_Knee", 36}, {"L_Foot", 37}, {"L_Toe", 38},
        {"R_Clavicle", 39}, {"R_Shoulder", 40}, {"R_Elbow", 41}, {"R_Hand", 42},
        {"R_Thumb1", 43}, {"R_Thumb2", 44}, {"R_Thumb3", 45},
        {"R_Index1", 47}, {"R_Index2", 48}, {"R_Index3", 49},
        {"R_Middle1", 51}, {"R_Middle2", 52}, {"R_Middle3", 53},
        {"R_Ring1", 55}, {"R_Ring2", 56}, {"R_Ring3", 57},
        {"R_Pinky1", 59}, {"R_Pinky2", 60}, {"R_Pinky3", 61},
        {"R_Hip", 62}, {"R_Knee", 63}, {"R_Foot", 64}, {"R_Toe", 65},
    };

    // Binary .viana loader (accepts "VALA" or legacy "VIAN" magic, version 3 absolute or 4 delta)
    std::shared_ptr<AnimClip> readViana(const std::filesystem::path& file) {
        std::vector<char> buf;
        if (!readFileBytes(file, buf) || buf.size() < 68) return nullptr;
        if (std::memcmp(buf.data(), "VALA", 4) != 0 && std::memcmp(buf.data(), "VIAN", 4) != 0) return nullptr;
        const uint32_t ver = readAt<uint32_t>(buf.data(), 4);
        const float fps = readAt<float>(buf.data(), 8);
        const uint32_t nf = readAt<uint32_t>(buf.data(), 12);
        const uint32_t nb = readAt<uint32_t>(buf.data(), 16);
        const uint32_t vloops = readAt<uint32_t>(buf.data(), 20);
        const uint32_t introF = readAt<uint32_t>(buf.data(), 24);
        if ((ver != 3 && ver != 4) || nb != 66 || nf < 1 || nf > uint32_t(kMaxFrames)
            || !std::isfinite(fps) || fps <= 0.f || fps > 240.f) return nullptr;

        const size_t boneEntrySize = ver >= 4 ? 44 : 32;
        const size_t headerSize = 68 + size_t(nb) * boneEntrySize;
        const size_t frameStride = 12 + size_t(nb) * 16;
        if (headerSize + size_t(nf) * frameStride != buf.size()) return nullptr;

        auto clip = std::make_shared<AnimClip>();
        clip->mode = ver >= 4 ? AnimClip::Mode::BinaryDelta : AnimClip::Mode::BinaryAbs;
        clip->fps = fps;
        clip->frames = int(nf);
        clip->introFrame = int(std::min<uint32_t>(introF, nf - 1));
        clip->loops = vloops != 0;
        clip->rootPos.resize(size_t(nf));
        clip->quats.resize(size_t(nf));

        for (size_t fi = 0; fi < size_t(nf); fi++) {
            const size_t off = headerSize + fi * frameStride;
            const float px = readAt<float>(buf.data(), off + 0);
            const float py = readAt<float>(buf.data(), off + 4);
            const float pz = readAt<float>(buf.data(), off + 8);
            if (!finiteVec(px, py, pz)) return nullptr;
            // Convert meters -> ValEngine cm (+X forward, +Y right, +Z up)
            clip->rootPos[fi] = ver == 4
                ? Vec3{-py * 100.f, -px * 100.f, pz * 100.f}
                : Vec3{ py * 100.f,  px * 100.f, pz * 100.f};
            for (size_t b = 0; b < 66; b++) {
                const size_t qoff = off + 12 + b * 16;
                const float qx = readAt<float>(buf.data(), qoff + 0);
                const float qy = readAt<float>(buf.data(), qoff + 4);
                const float qz = readAt<float>(buf.data(), qoff + 8);
                const float qw = readAt<float>(buf.data(), qoff + 12);
                if (!finiteQuat(qx, qy, qz, qw)) return nullptr;
                clip->quats[fi][b] = normal({qx, qy, qz, qw});
            }
        }
        return clip;
    }

    // Minimal strict JSON reader for .json animation files
    struct JsonCursor {
        const char* p = nullptr;
        const char* end = nullptr;
        bool ok = true;

        void skipWs() {
            while (p < end && (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n')) ++p;
        }

        bool take(char c) {
            skipWs();
            if (p < end && *p == c) { ++p; return true; }
            return false;
        }

        bool readString(std::string& out) {
            skipWs();
            if (p >= end || *p != '"') return ok = false;
            ++p;
            out.clear();
            while (p < end) {
                const char c = *p++;
                if (c == '"') return true;
                if (c == '\\') {
                    if (p >= end) return ok = false;
                    const char esc = *p++;
                    switch (esc) {
                        case '"': case '\\': case '/': out.push_back(esc); break;
                        case 'b': out.push_back('\b'); break;
                        case 'f': out.push_back('\f'); break;
                        case 'n': out.push_back('\n'); break;
                        case 'r': out.push_back('\r'); break;
                        case 't': out.push_back('\t'); break;
                        default: return ok = false;
                    }
                } else if (static_cast<unsigned char>(c) < 0x20) {
                    return ok = false;
                } else {
                    out.push_back(c);
                }
            }
            return ok = false;
        }

        bool readNumber(float& out) {
            skipWs();
            if (p >= end) return ok = false;
            const char* start = p;
            if (*p == '-') ++p;
            if (p >= end || !std::isdigit(static_cast<unsigned char>(*p))) return ok = false;
            if (*p == '0') ++p;
            else while (p < end && std::isdigit(static_cast<unsigned char>(*p))) ++p;
            if (p < end && *p == '.') {
                ++p;
                if (p >= end || !std::isdigit(static_cast<unsigned char>(*p))) return ok = false;
                while (p < end && std::isdigit(static_cast<unsigned char>(*p))) ++p;
            }
            if (p < end && (*p == 'e' || *p == 'E')) {
                ++p;
                if (p < end && (*p == '+' || *p == '-')) ++p;
                if (p >= end || !std::isdigit(static_cast<unsigned char>(*p))) return ok = false;
                while (p < end && std::isdigit(static_cast<unsigned char>(*p))) ++p;
            }
            const std::string tok(start, p);
            try {
                size_t used = 0;
                const float v = std::stof(tok, &used);
                if (used != tok.size() || !std::isfinite(v)) return ok = false;
                out = v;
                return true;
            } catch (...) {
                return ok = false;
            }
        }

        bool readBool(bool& out) {
            skipWs();
            if (size_t(end - p) >= 4 && std::memcmp(p, "true", 4) == 0) { p += 4; out = true; return true; }
            if (size_t(end - p) >= 5 && std::memcmp(p, "false", 5) == 0) { p += 5; out = false; return true; }
            return ok = false;
        }

        bool skipValue(int depth = 0) {
            if (depth > 32) return ok = false;
            skipWs();
            if (p >= end) return ok = false;
            if (*p == '"') { std::string tmp; return readString(tmp); }
            if (*p == 't' || *p == 'f') { bool tmp = false; return readBool(tmp); }
            if (*p == 'n') {
                if (size_t(end - p) >= 4 && std::memcmp(p, "null", 4) == 0) { p += 4; return true; }
                return ok = false;
            }
            if (*p == '-' || std::isdigit(static_cast<unsigned char>(*p))) { float tmp = 0; return readNumber(tmp); }
            if (*p == '[') {
                ++p;
                if (take(']')) return true;
                while (ok) {
                    if (!skipValue(depth + 1)) return false;
                    if (take(']')) return true;
                    if (!take(',')) return ok = false;
                }
                return false;
            }
            if (*p == '{') {
                ++p;
                if (take('}')) return true;
                std::string k;
                while (ok) {
                    if (!readString(k) || !take(':') || !skipValue(depth + 1)) return false;
                    if (take('}')) return true;
                    if (!take(',')) return ok = false;
                }
                return false;
            }
            return ok = false;
        }

        bool readFloatArray(float* out, size_t count) {
            if (!take('[')) return ok = false;
            for (size_t i = 0; i < count; i++) {
                if (i > 0 && !take(',')) return ok = false;
                if (!readNumber(out[i])) return false;
            }
            return take(']') ? true : (ok = false);
        }
    };

    std::shared_ptr<AnimClip> readJsonAnim(const std::filesystem::path& file) {
        std::vector<char> buf;
        if (!readFileBytes(file, buf)) return nullptr;
        JsonCursor js{buf.data(), buf.data() + buf.size()};
        if (!js.take('{')) return nullptr;

        auto clip = std::make_shared<AnimClip>();
        clip->mode = AnimClip::Mode::ValDelta;
        bool hasFrames = false;
        float introF = 0.f;

        if (!js.take('}')) {
            std::string key;
            while (js.ok) {
                if (!js.readString(key) || !js.take(':')) return nullptr;
                if (key == "fps") {
                    if (!js.readNumber(clip->fps) || clip->fps <= 0.f || clip->fps > 240.f) return nullptr;
                } else if (key == "loop") {
                    if (!js.readBool(clip->loops)) return nullptr;
                } else if (key == "intro_frame") {
                    if (!js.readNumber(introF) || introF < 0.f) return nullptr;
                } else if (key == "frames") {
                    if (!js.take('[')) return nullptr;
                    hasFrames = true;
                    if (!js.take(']')) {
                        while (js.ok) {
                            if (clip->rootPos.size() >= size_t(kMaxFrames)) return nullptr;
                            if (!js.take('{')) return nullptr;
                            Vec3 rp{};
                            auto qs = identityFrame();
                            if (!js.take('}')) {
                                std::string fkey;
                                while (js.ok) {
                                    if (!js.readString(fkey) || !js.take(':')) return nullptr;
                                    if (fkey == "root") {
                                        float v[3]{};
                                        if (!js.readFloatArray(v, 3) || !finiteVec(v[0], v[1], v[2])) return nullptr;
                                        rp = {v[0], v[1], v[2]};
                                    } else if (fkey == "bones") {
                                        if (!js.take('{')) return nullptr;
                                        if (!js.take('}')) {
                                            std::string bname;
                                            while (js.ok) {
                                                if (!js.readString(bname) || !js.take(':')) return nullptr;
                                                float q[4]{};
                                                if (!js.readFloatArray(q, 4) || !finiteQuat(q[0], q[1], q[2], q[3])) return nullptr;
                                                const int slot = animBoneSlot(bname);
                                                if (slot >= 0) qs[size_t(slot)] = normal({q[0], q[1], q[2], q[3]});
                                                if (js.take('}')) break;
                                                if (!js.take(',')) return nullptr;
                                            }
                                        }
                                    } else if (!js.skipValue()) {
                                        return nullptr;
                                    }
                                    if (js.take('}')) break;
                                    if (!js.take(',')) return nullptr;
                                }
                            }
                            clip->rootPos.push_back(rp);
                            clip->quats.push_back(qs);
                            if (js.take(']')) break;
                            if (!js.take(',')) return nullptr;
                        }
                    }
                } else if (!js.skipValue()) {
                    return nullptr;
                }
                if (js.take('}')) break;
                if (!js.take(',')) return nullptr;
            }
        }
        js.skipWs();
        if (!js.ok || js.p != js.end || !hasFrames || clip->rootPos.empty()) return nullptr;
        clip->frames = int(clip->rootPos.size());
        clip->introFrame = std::clamp(int(introF), 0, clip->frames - 1);
        return clip;
    }

    // Plain-text .txt keyframe loader:
    //   fps 30
    //   loop 1
    //   intro 0
    //   frame [rx ry rz]
    //   BoneName qx qy qz qw
    std::shared_ptr<AnimClip> readTextAnim(const std::filesystem::path& file) {
        std::vector<char> buf;
        if (!readFileBytes(file, buf)) return nullptr;
        std::istringstream in(std::string(buf.data(), buf.size()));
        auto clip = std::make_shared<AnimClip>();
        clip->mode = AnimClip::Mode::ValDelta;
        int introF = 0;
        std::string line;

        while (std::getline(in, line)) {
            const size_t hash = line.find('#');
            if (hash != std::string::npos) line.resize(hash);
            std::istringstream ls(line);
            std::string tok;
            if (!(ls >> tok)) continue;

            if (tok == "fps") {
                float v = 0.f;
                if (!(ls >> v) || !std::isfinite(v) || v <= 0.f || v > 240.f) return nullptr;
                clip->fps = v;
            } else if (tok == "loop") {
                std::string lv;
                if (!(ls >> lv)) return nullptr;
                if (lv == "1" || lv == "true") clip->loops = true;
                else if (lv == "0" || lv == "false") clip->loops = false;
                else return nullptr;
            } else if (tok == "intro") {
                if (!(ls >> introF) || introF < 0) return nullptr;
            } else if (tok == "frame") {
                if (clip->rootPos.size() >= size_t(kMaxFrames)) return nullptr;
                float rx = 0.f, ry = 0.f, rz = 0.f;
                if (ls >> rx) {
                    if (!(ls >> ry >> rz) || !finiteVec(rx, ry, rz)) return nullptr;
                }
                clip->rootPos.push_back({rx, ry, rz});
                clip->quats.push_back(identityFrame());
            } else {
                if (clip->quats.empty()) return nullptr;
                float qx = 0.f, qy = 0.f, qz = 0.f, qw = 0.f;
                if (!(ls >> qx >> qy >> qz >> qw) || !finiteQuat(qx, qy, qz, qw)) return nullptr;
                const int slot = animBoneSlot(tok);
                if (slot >= 0) clip->quats.back()[size_t(slot)] = normal({qx, qy, qz, qw});
            }
        }

        if (clip->rootPos.empty()) return nullptr;
        clip->frames = int(clip->rootPos.size());
        clip->introFrame = std::clamp(introF, 0, clip->frames - 1);
        return clip;
    }
}

int animBoneSlot(std::string_view name) {
    for (const SlotEntry& e : kBoneSlots)
        if (name == e.name) return e.slot;
    return -1;
}

std::shared_ptr<AnimClip> readAnim(const std::filesystem::path& file) {
    const std::string ext = lowerExt(file);
    if (ext == ".viana") return readViana(file);
    if (ext == ".json") return readJsonAnim(file);
    if (ext == ".txt") return readTextAnim(file);
    return nullptr;
}
