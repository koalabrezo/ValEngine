#include "app/rhythm/osu_skin.h"
#include "app/rhythm/osu_import.h"
#include "app/hud_style.h"
#include "engine/video/video_player.h"
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <wincodec.h>
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <sstream>

namespace fs = std::filesystem;

namespace {
    template <class T> using P = Microsoft::WRL::ComPtr<T>;
    constexpr double kFadeIn = 0.25, kFadeOut = 0.18, kJudgeLast = 0.55;
    constexpr float kFarRing = 2.8f;

    std::string trim(std::string s) {
        while (!s.empty() && (s.back() == '\r' || s.back() == '\n' || s.back() == ' ' || s.back() == '\t')) s.pop_back();
        size_t i = 0;
        while (i < s.size() && (s[i] == ' ' || s[i] == '\t')) i++;
        if (i > 0) s.erase(0, i);
        return s;
    }

    std::string lowerStr(std::string s) {
        for (char& c : s) c = char(std::tolower(static_cast<unsigned char>(c)));
        return s;
    }

    std::string sanitizeName(const std::string& raw) {
        std::string out;
        for (unsigned char c : raw) {
            if (c < 32 || std::string("<>:\"/\\|?*").find(char(c)) != std::string::npos) continue;
            out.push_back(char(c));
        }
        out = trim(out);
        while (!out.empty() && (out.back() == '.' || out.back() == ' ')) out.pop_back();
        if (out.size() > 64) out.resize(64);
        return out.empty() ? "osu_skin" : out;
    }

    fs::path findAsset(const fs::path& dir, const std::string& stem, const std::vector<std::string>& exts) {
        std::error_code e;
        // Prefer @2x HD sprites first (like WhiteCat / mrekk skins)
        for (const char* suffix : {"@2x", ""}) {
            for (const std::string& ext : exts) {
                const fs::path p = dir / pathOf(stem + suffix + ext);
                if (fs::exists(p, e)) return p;
            }
        }
        return {};
    }

    // Loads a static osu! sprite or falls back to the first visible frame of an animated sequence (e.g. hit0-0@2x.png).
    LoadedTexture loadAnimatedOrStatic(ID3D11Device* dev, const fs::path& dir, const std::string& stem,
        const std::vector<std::string>& exts, bool trimTransparent) {
        if (const fs::path p = findAsset(dir, stem, exts); !p.empty()) {
            LoadedTexture t = loadImageTexture(dev, p, trimTransparent);
            if (t.valid()) return t;
        }
        for (int frame = 0; frame <= 30; frame++) {
            const fs::path p = findAsset(dir, stem + "-" + std::to_string(frame), exts);
            if (p.empty()) {
                if (frame == 0) break;
                continue;
            }
            LoadedTexture t = loadImageTexture(dev, p, trimTransparent);
            if (t.valid()) return t;
        }
        return {};
    }

    bool loadWavNative(const fs::path& file, SoundEvent& out, float gain) {
        std::ifstream in(file, std::ios::binary);
        if (!in) return false;
        std::vector<unsigned char> buf((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        if (buf.size() < 44 || std::memcmp(buf.data(), "RIFF", 4) != 0 || std::memcmp(buf.data() + 8, "WAVE", 4) != 0) return false;
        auto u16 = [&](size_t off) { return unsigned(buf[off]) | (unsigned(buf[off + 1]) << 8); };
        auto u32 = [&](size_t off) { return u16(off) | (u16(off + 2) << 16); };

        unsigned fmt = 0, channels = 0, rate = 0, bits = 0;
        size_t dataOff = 0, dataSize = 0;
        for (size_t p = 12; p + 8 <= buf.size();) {
            const unsigned sz = u32(p + 4);
            if (p + 8 + sz > buf.size()) break;
            if (std::memcmp(buf.data() + p, "fmt ", 4) == 0 && sz >= 16) {
                fmt = u16(p + 8);
                channels = u16(p + 10);
                rate = u32(p + 12);
                bits = u16(p + 22);
            } else if (std::memcmp(buf.data() + p, "data", 4) == 0) {
                dataOff = p + 8;
                dataSize = sz;
            }
            p += 8 + sz + (sz & 1);
        }
        if (fmt != 1 || (bits != 16) || (channels != 1 && channels != 2) || rate < 8000 || rate > 96000 || dataSize < 4) return false;
        const size_t frames = std::min(dataSize / (2 * channels), size_t(rate * 2));
        Variation v;
        v.rate = int(rate);
        v.pcm.resize(frames);
        const auto* src = reinterpret_cast<const short*>(buf.data() + dataOff);
        for (size_t i = 0; i < frames; i++) {
            v.pcm[i] = channels == 1 ? src[i] : short((int(src[i * 2]) + int(src[i * 2 + 1])) / 2);
        }
        SoundVoice voice;
        voice.gain = gain;
        voice.variations.push_back(std::move(v));
        out = {};
        out.name = textOf(file.stem());
        out.voices.push_back(std::move(voice));
        return true;
    }

    bool loadSoundEvent(const fs::path& file, SoundEvent& out, float gain = 1.0f) {
        if (file.empty()) return false;
        if (lowerStr(textOf(file.extension())) == ".wav" && loadWavNative(file, out, gain)) return true;
        const SoundTrack track = readSoundTrack(file);
        if (track.rate <= 0 || track.middle.empty()) return false;
        const size_t maxSamples = std::min(track.middle.size(), size_t(track.rate * 2));
        Variation v;
        v.rate = track.rate;
        v.pcm.resize(maxSamples);
        for (size_t i = 0; i < maxSamples; i++) {
            v.pcm[i] = short(std::clamp(track.middle[i], -1.f, 1.f) * 32000.f);
        }
        SoundVoice voice;
        voice.gain = gain;
        voice.variations.push_back(std::move(v));
        out = {};
        out.name = textOf(file.stem());
        out.voices.push_back(std::move(voice));
        return true;
    }

    ImU32 rgba(unsigned char r, unsigned char g, unsigned char b, float a) {
        return IM_COL32(r, g, b, int(255.f * std::clamp(a, 0.f, 1.f)));
    }
}

LoadedTexture loadImageTexture(ID3D11Device* device, const fs::path& file, bool trimTransparent) {
    LoadedTexture res;
    if (!device || file.empty()) return res;
    std::error_code e;
    if (!fs::exists(file, e)) return res;

    const bool com = SUCCEEDED(CoInitializeEx(nullptr, COINIT_MULTITHREADED));
    {
        P<IWICImagingFactory> factory;
        P<IWICBitmapDecoder> decoder;
        P<IWICBitmapFrameDecode> frame;
        P<IWICFormatConverter> conv;
        if (SUCCEEDED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&factory)))
            && SUCCEEDED(factory->CreateDecoderFromFilename(file.c_str(), nullptr, GENERIC_READ, WICDecodeMetadataCacheOnLoad, &decoder))
            && SUCCEEDED(decoder->GetFrame(0, &frame))
            && SUCCEEDED(factory->CreateFormatConverter(&conv))
            && SUCCEEDED(conv->Initialize(frame.Get(), GUID_WICPixelFormat32bppRGBA, WICBitmapDitherTypeNone, nullptr, 0.0, WICBitmapPaletteTypeCustom))) {
            UINT w = 0, h = 0;
            if (SUCCEEDED(conv->GetSize(&w, &h)) && w > 0 && h > 0 && w <= 8192 && h <= 8192) {
                std::vector<BYTE> pixels(size_t(w) * size_t(h) * 4);
                if (SUCCEEDED(conv->CopyPixels(nullptr, w * 4, UINT(pixels.size()), pixels.data()))) {
                    // Reject 1x1/2x2 or fully-transparent blank placeholder PNGs used by many osu! skins
                    UINT minX = w, minY = h, maxX = 0, maxY = 0;
                    bool hasVisible = false;
                    if (w > 2 || h > 2) {
                        for (UINT y = 0; y < h; y++) {
                            const BYTE* row = pixels.data() + size_t(y) * size_t(w) * 4;
                            for (UINT x = 0; x < w; x++) {
                                if (row[size_t(x) * 4 + 3] > 8) {
                                    hasVisible = true;
                                    if (x < minX) minX = x;
                                    if (x > maxX) maxX = x;
                                    if (y < minY) minY = y;
                                    if (y > maxY) maxY = y;
                                }
                            }
                        }
                    }
                    if (hasVisible) {
                        UINT outW = w, outH = h;
                        const BYTE* srcData = pixels.data();
                        std::vector<BYTE> cropped;
                        if (trimTransparent && maxX >= minX && maxY >= minY) {
                            minX = minX > 2 ? minX - 2 : 0;
                            minY = minY > 2 ? minY - 2 : 0;
                            maxX = std::min(w - 1, maxX + 2);
                            maxY = std::min(h - 1, maxY + 2);
                            outW = maxX - minX + 1;
                            outH = maxY - minY + 1;
                            cropped.resize(size_t(outW) * size_t(outH) * 4);
                            for (UINT y = 0; y < outH; y++) {
                                const BYTE* srcRow = pixels.data() + (size_t(minY + y) * size_t(w) + size_t(minX)) * 4;
                                std::memcpy(cropped.data() + size_t(y) * size_t(outW) * 4, srcRow, size_t(outW) * 4);
                            }
                            srcData = cropped.data();
                        }
                        D3D11_TEXTURE2D_DESC desc{};
                        desc.Width = outW;
                        desc.Height = outH;
                        desc.MipLevels = 1;
                        desc.ArraySize = 1;
                        desc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
                        desc.SampleDesc.Count = 1;
                        desc.Usage = D3D11_USAGE_IMMUTABLE;
                        desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
                        D3D11_SUBRESOURCE_DATA initData{srcData, outW * 4, 0};
                        P<ID3D11Texture2D> tex;
                        if (SUCCEEDED(device->CreateTexture2D(&desc, &initData, &tex))
                            && SUCCEEDED(device->CreateShaderResourceView(tex.Get(), nullptr, &res.view))) {
                            res.width = int(outW);
                            res.height = int(outH);
                        }
                    }
                }
            }
        }
    }
    if (com) CoUninitialize();
    return res;
}

void OsuSkin::init(ID3D11Device* device, const fs::path& skinsRoot) {
    dev_ = device;
    root_ = skinsRoot;
    std::error_code e;
    fs::create_directories(root_, e);
    refreshList();
    select(0);
}

void OsuSkin::refreshList() {
    const std::string prev = current_ >= 0 && current_ < int(names_.size()) ? names_[size_t(current_)] : "";
    names_.clear();
    folders_.clear();
    names_.push_back("osu! Default");
    folders_.emplace_back();
    std::error_code e;
    for (fs::directory_iterator it(root_, e), end; !e && it != end; it.increment(e)) {
        if (!it->is_directory(e)) continue;
        names_.push_back(textOf(it->path().filename()));
        folders_.push_back(it->path());
    }
    current_ = 0;
    for (size_t i = 1; i < names_.size(); i++) {
        if (names_[i] == prev) { current_ = int(i); break; }
    }
}

bool OsuSkin::importOsk(const fs::path& oskPath, std::string& message) {
    std::error_code e;
    if (!fs::exists(oskPath, e)) {
        message = "Skin file not found";
        return false;
    }
    const std::string name = sanitizeName(textOf(oskPath.stem()));
    fs::path dest = root_ / pathOf(name);
    if (fs::exists(dest, e)) fs::remove_all(dest, e);
    if (!extractZipArchive(oskPath, dest, message)) return false;

    // Some .osk archives wrap files inside a single top-level folder
    fs::path effective = dest;
    if (!fs::exists(dest / L"skin.ini", e) && !fs::exists(dest / L"hitcircle.png", e)) {
        for (fs::directory_iterator it(dest, e), end; !e && it != end; it.increment(e)) {
            if (it->is_directory(e) && (fs::exists(it->path() / L"skin.ini", e) || fs::exists(it->path() / L"hitcircle.png", e))) {
                effective = it->path();
                break;
            }
        }
        if (effective != dest) {
            for (fs::directory_iterator it(effective, e), end; !e && it != end; it.increment(e)) {
                fs::rename(it->path(), dest / it->path().filename(), e);
            }
            fs::remove_all(effective, e);
        }
    }

    refreshList();
    for (size_t i = 1; i < names_.size(); i++) {
        if (names_[i] == name) {
            select(int(i));
            break;
        }
    }
    message = "Loaded osu! skin: " + name;
    return true;
}

void OsuSkin::clearTextures() {
    hitCircle_ = hitOverlay_ = approachCircle_ = followPoint_ = {};
    hit300_ = hit100_ = hitMiss_ = {};
    for (auto& d : digits_) d = {};
    hasHitNormal_ = hasHitClap_ = hasComboBreak_ = false;
    // Vibrant osu! default combo palette (Hot Pink, Cyan, Gold, Mint)
    combos_ = {{255, 92, 168}, {0, 218, 255}, {255, 210, 63}, {110, 240, 140}};
}

void OsuSkin::select(int index) {
    if (names_.empty()) refreshList();
    current_ = std::clamp(index, 0, int(names_.size()) - 1);
    clearTextures();
    if (current_ > 0 && current_ < int(folders_.size())) loadSkinFolder(folders_[size_t(current_)]);
}

void OsuSkin::loadSkinFolder(const fs::path& dir) {
    std::string digitPrefix = "default";
    std::vector<std::array<unsigned char, 3>> parsedCombos;

    std::ifstream ini(dir / L"skin.ini");
    if (ini) {
        std::string line, section;
        while (std::getline(ini, line)) {
            line = trim(line);
            if (line.empty() || line.starts_with("//")) continue;
            if (line.front() == '[' && line.back() == ']') {
                section = lowerStr(line.substr(1, line.size() - 2));
                continue;
            }
            const auto colon = line.find(':');
            if (colon == std::string::npos) continue;
            const std::string k = lowerStr(trim(line.substr(0, colon)));
            const std::string v = trim(line.substr(colon + 1));
            if (section == "colours" && k.starts_with("combo") && k.size() == 6 && std::isdigit(static_cast<unsigned char>(k[5]))) {
                int r = 255, g = 255, b = 255;
                char sep = 0;
                std::istringstream ss(v);
                if (ss >> r >> sep >> g >> sep >> b) {
                    parsedCombos.push_back({static_cast<unsigned char>(std::clamp(r, 0, 255)),
                        static_cast<unsigned char>(std::clamp(g, 0, 255)),
                        static_cast<unsigned char>(std::clamp(b, 0, 255))});
                }
            } else if (section == "fonts" && k == "hitcircleprefix" && !v.empty()) {
                digitPrefix = v;
                std::replace(digitPrefix.begin(), digitPrefix.end(), '\\', '/');
            }
        }
    }
    if (!parsedCombos.empty()) combos_ = std::move(parsedCombos);

    const std::vector<std::string> imgExts{".png", ".jpg"};
    hitCircle_ = loadImageTexture(dev_, findAsset(dir, "hitcircle", imgExts));
    hitOverlay_ = loadImageTexture(dev_, findAsset(dir, "hitcircleoverlay", imgExts));
    approachCircle_ = loadImageTexture(dev_, findAsset(dir, "approachcircle", imgExts));
    followPoint_ = loadAnimatedOrStatic(dev_, dir, "followpoint", imgExts, true);
    hit300_ = loadAnimatedOrStatic(dev_, dir, "hit300", imgExts, true);
    hit100_ = loadAnimatedOrStatic(dev_, dir, "hit100", imgExts, true);
    hitMiss_ = loadAnimatedOrStatic(dev_, dir, "hit0", imgExts, true);

    for (int d = 0; d < 10; d++) {
        fs::path p = findAsset(dir, digitPrefix + "-" + std::to_string(d), imgExts);
        if (p.empty() && digitPrefix != "default") p = findAsset(dir, "default-" + std::to_string(d), imgExts);
        digits_[size_t(d)] = loadImageTexture(dev_, p);
    }

    const std::vector<std::string> sndExts{".wav", ".mp3", ".ogg"};
    const auto loadFirstValid = [&](const std::vector<std::string>& stems, SoundEvent& out, float gain) {
        for (const std::string& st : stems) {
            for (const std::string& ext : sndExts) {
                const fs::path p = dir / pathOf(st + ext);
                std::error_code e;
                if (fs::exists(p, e) && loadSoundEvent(p, out, gain)) return true;
            }
        }
        return false;
    };
    hasHitNormal_ = loadFirstValid({"normal-hitnormal", "soft-hitnormal", "drum-hitnormal"}, hitNormal_, 1.35f);
    hasHitClap_ = loadFirstValid({"normal-hitclap", "soft-hitclap", "drum-hitclap"}, hitClap_, 1.0f);
    hasComboBreak_ = loadFirstValid({"combobreak"}, comboBreak_, 0.85f);
}

bool OsuSkin::playHitSound(Sound& sound, Judgement judgement, float volume) {
    if (volume <= 0 || judgement == Judgement::None) return false;
    if (judgement == Judgement::Miss) {
        if (!hasComboBreak_) return false;
        sound.playApart(comboBreak_, volume * volume * 0.7f);
        return true;
    }
    if (!hasHitNormal_) return false;
    const float g = judgement == Judgement::Perfect ? 1.0f : 0.72f;
    sound.playApart(hitNormal_, volume * volume * g);
    return true;
}

void OsuSkin::drawPlayfield(ImDrawList* dl, const VideoArea& area, const Beatmap& map, const RhythmGame& game, double time, float dim) const {
    const float H = area.size.y;
    const float r = map.size * H;
    const double approach = map.approach / 1000.0;

    // 1. Background Dim over the video/background image (just like osu! Background Dim 0-95%)
    if (dim > 0.01f) {
        dl->AddRectFilled(area.pos, area.at(1, 1), IM_COL32(4, 6, 12, int(255.f * std::clamp(dim, 0.f, 0.95f))));
    }

    const auto& states = game.states();
    const size_t n = std::min(map.orbs.size(), states.size());

    // Collect currently active orbs (oldest first)
    std::vector<size_t> active;
    for (size_t i = 0; i < n; i++) {
        const Orb& o = map.orbs[i];
        const OrbState& s = states[i];
        if (s.skipped) continue;
        if (time < o.time - approach) break;
        if (s.result != Judgement::None) continue;
        if (time > o.end() + map.late / 1000.0 + kFadeOut) continue;
        active.push_back(i);
    }

    // 2. Follow points between consecutive visible orbs of the same combo
    for (size_t k = 0; k + 1 < active.size(); k++) {
        const Orb& a = map.orbs[active[k]];
        const Orb& b = map.orbs[active[k + 1]];
        if (b.comboNumber <= 1 || b.time - a.time > 1.2) continue;
        const ImVec2 p0 = area.at(a.x, a.y), p1 = area.at(b.x, b.y);
        const float dx = p1.x - p0.x, dy = p1.y - p0.y;
        const float dist = std::hypot(dx, dy);
        if (dist < r * 2.2f) continue;
        const float appearB = float(std::clamp((time - (b.time - approach)) / std::min(kFadeIn, approach * 0.5), 0.0, 1.0));
        const int dots = std::clamp(int((dist - r * 2.0f) / (r * 0.55f)), 2, 10);
        for (int d = 1; d <= dots; d++) {
            const float f = float(d) / float(dots + 1);
            const ImVec2 pt{p0.x + dx * f, p0.y + dy * f};
            const float aDot = appearB * 0.55f;
            if (followPoint_.valid()) {
                const float s = r * 0.14f;
                dl->AddImage(ImTextureID(reinterpret_cast<intptr_t>(followPoint_.view.Get())),
                    {pt.x - s, pt.y - s}, {pt.x + s, pt.y + s}, {0, 0}, {1, 1}, rgba(255, 255, 255, aDot));
            } else {
                dl->AddCircleFilled(pt, std::max(2.5f, r * 0.055f), rgba(255, 255, 255, aDot));
            }
        }
    }

    // 3. Draw osu! orbs back-to-front (so the next orb to shoot is always on top!)
    for (size_t k = active.size(); k-- > 0;) {
        const size_t idx = active[k];
        const Orb& o = map.orbs[idx];
        const OrbState& s = states[idx];
        const double appears = o.time - approach;
        float alpha = float(std::clamp((time - appears) / std::min(kFadeIn, approach * 0.45), 0.0, 1.0));
        if (alpha <= 0.01f) continue;

        const ImVec2 c = area.at(o.x, o.y);
        const auto col = combos_.empty() ? std::array<unsigned char, 3>{255, 102, 170}
            : combos_[size_t(std::max(0, o.comboIndex)) % combos_.size()];
        const float spriteR = r * 1.06f;

        if (hitCircle_.valid()) {
            dl->AddImage(ImTextureID(reinterpret_cast<intptr_t>(hitCircle_.view.Get())),
                {c.x - spriteR, c.y - spriteR}, {c.x + spriteR, c.y + spriteR}, {0, 0}, {1, 1}, rgba(col[0], col[1], col[2], alpha));
            if (hitOverlay_.valid()) {
                dl->AddImage(ImTextureID(reinterpret_cast<intptr_t>(hitOverlay_.view.Get())),
                    {c.x - spriteR, c.y - spriteR}, {c.x + spriteR, c.y + spriteR}, {0, 0}, {1, 1}, rgba(255, 255, 255, alpha));
            }
        } else {
            // Crisp built-in osu! standard circle: outer shadow, vibrant combo fill, glossy top highlight, bright white rim
            dl->AddCircleFilled(c, r * 1.06f, IM_COL32(0, 0, 0, int(115 * alpha)), 48);
            dl->AddCircleFilled(c, r * 0.96f, rgba(col[0], col[1], col[2], alpha * 0.88f), 48);
            dl->AddCircleFilled({c.x, c.y - r * 0.14f}, r * 0.68f, rgba(255, 255, 255, alpha * 0.18f), 36);
            dl->AddCircle(c, r * 0.96f, rgba(255, 255, 255, alpha), 48, std::max(3.f, r * 0.10f));
        }

        // Hold orb indicator: unmistakable golden halo before hit + bright live progress ring while held
        if (o.type == OrbType::Hold) {
            const bool activelyHeld = s.holding() && time <= s.coveredUntil;
            dl->AddCircle(c, r * 1.13f, rgba(255, 210, 60, alpha * (s.holding() ? 0.35f : 0.85f)), 48, std::max(3.f, r * 0.085f));
            dl->AddCircle(c, r * 0.72f, rgba(255, 230, 120, alpha * 0.8f), 40, std::max(2.f, r * 0.055f));
            if (s.holding()) {
                const double end = std::max(o.end(), s.hitAt + 0.06);
                const float done = float(std::clamp((time - s.hitAt) / std::max(0.06, end - s.hitAt), 0.0, 1.0));
                dl->PathArcTo(c, r * 1.16f, -1.5707963f, -1.5707963f + 6.2831853f * done, 56);
                const ImU32 arcCol = activelyHeld ? rgba(80, 255, 160, 1.0f) : rgba(255, 95, 95, 0.95f);
                dl->PathStroke(arcCol, 0, std::max(5.f, r * 0.16f));
            }
        }

        // Combo number inside the circle (using .osk digit sprites if present, otherwise crisp bold text)
        const std::string numStr = std::to_string(std::max(1, o.comboNumber));
        bool hasAllDigits = true;
        for (char ch : numStr) {
            if (ch < '0' || ch > '9' || !digits_[size_t(ch - '0')].valid()) { hasAllDigits = false; break; }
        }
        if (hasAllDigits) {
            const float dh = r * 0.85f;
            float totalW = 0;
            for (char ch : numStr) {
                const auto& dt = digits_[size_t(ch - '0')];
                totalW += dh * dt.aspect() * 0.85f;
            }
            float x = c.x - totalW * 0.5f;
            for (char ch : numStr) {
                const auto& dt = digits_[size_t(ch - '0')];
                const float dw = dh * dt.aspect();
                dl->AddImage(ImTextureID(reinterpret_cast<intptr_t>(dt.view.Get())),
                    {x, c.y - dh * 0.5f}, {x + dw, c.y + dh * 0.5f}, {0, 0}, {1, 1}, rgba(255, 255, 255, alpha));
                x += dw * 0.85f;
            }
        } else {
            hud::draw(hud::Font::Number, {c.x, c.y}, r * 0.92f, rgba(255, 255, 255, alpha), numStr.c_str(), dl);
        }

        // Approach circle shrinking smoothly onto the orb
        if (time < o.time && !s.holding()) {
            const float left = float(std::clamp((o.time - time) / approach, 0.0, 1.0));
            const float ar = r * (1.0f + (kFarRing - 1.0f) * left);
            if (approachCircle_.valid()) {
                const float sr = ar * 1.06f;
                dl->AddImage(ImTextureID(reinterpret_cast<intptr_t>(approachCircle_.view.Get())),
                    {c.x - sr, c.y - sr}, {c.x + sr, c.y + sr}, {0, 0}, {1, 1}, rgba(col[0], col[1], col[2], alpha * 0.95f));
            } else {
                dl->AddCircle(c, ar, IM_COL32(0, 0, 0, int(90 * alpha)), 64, std::max(4.f, r * 0.11f));
                dl->AddCircle(c, ar, rgba(col[0], col[1], col[2], alpha * 0.95f), 64, std::max(2.5f, r * 0.07f));
            }
        }
    }

    // 4. Hit judgements (300 / 100 / X or .osk hit300/hit100/hit0 sprites)
    for (size_t i = 0; i < n; i++) {
        const Orb& o = map.orbs[i];
        const OrbState& s = states[i];
        if (s.result == Judgement::None) continue;
        const float f = float((time - s.doneAt) / kJudgeLast);
        if (f < 0.f || f > 1.f) continue;
        const float alpha = std::min(1.f, (1.f - f) * 2.2f);
        const ImVec2 c = area.at(o.x, o.y);
        const LoadedTexture* tex = s.result == Judgement::Perfect ? &hit300_
            : s.result == Judgement::Ok ? &hit100_ : &hitMiss_;

        if (tex && tex->valid()) {
            const float pop = 0.85f + 0.25f * std::min(1.f, f * 5.f);
            float jh = r * 0.88f * pop;
            float jw = jh * tex->aspect();
            const float maxW = r * 1.9f * pop;
            if (jw > maxW) {
                jh *= maxW / jw;
                jw = maxW;
            }
            dl->AddImage(ImTextureID(reinterpret_cast<intptr_t>(tex->view.Get())),
                {c.x - jw * 0.5f, c.y - jh * 0.5f}, {c.x + jw * 0.5f, c.y + jh * 0.5f}, {0, 0}, {1, 1}, rgba(255, 255, 255, alpha));
        } else {
            const char* label = s.result == Judgement::Perfect ? "300" : s.result == Judgement::Ok ? "100" : "X";
            const ImU32 col = s.result == Judgement::Perfect ? rgba(80, 225, 255, alpha)
                : s.result == Judgement::Ok ? rgba(110, 245, 130, alpha) : rgba(255, 75, 95, alpha);
            hud::draw(hud::Font::Number, {c.x, c.y - H * 0.02f * f}, r * 0.85f, col, label, dl);
        }
    }
}
