#include "app/rhythm/osu_import.h"
#include "game/rhythm/beatmap.h"
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <vector>

namespace fs = std::filesystem;

namespace {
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
        if (out.size() > 75) out.resize(75);
        return out.empty() ? "osu_song" : out;
    }

    std::vector<std::string> splitCsv(const std::string& s) {
        std::vector<std::string> r;
        std::string cur;
        for (char c : s) {
            if (c == ',') {
                r.push_back(cur);
                cur.clear();
            } else {
                cur.push_back(c);
            }
        }
        r.push_back(cur);
        return r;
    }

    fs::path findSiblingCaseInsensitive(const fs::path& dir, const std::string& name) {
        if (name.empty()) return {};
        std::error_code e;
        const fs::path direct = dir / pathOf(name);
        if (fs::exists(direct, e)) return direct;
        const std::string want = lowerStr(name);
        for (fs::directory_iterator it(dir, e), end; !e && it != end; it.increment(e)) {
            if (lowerStr(textOf(it->path().filename())) == want) return it->path();
        }
        return {};
    }

    struct TimingPoint {
        double time = 0;
        double beatLength = 500;
        bool uninherited = true;
    };

    struct OsuHit {
        float x = 256, y = 192;
        double time = 0;
        int type = 1;
        std::vector<std::string> extra;
    };

    struct ParsedOsu {
        int mode = 0;
        std::string audioFilename;
        std::string artist, title, version, source, tags, creator;
        std::string bgFile;
        float ar = 7.f, cs = 4.f, od = 6.f, sliderMult = 1.4f;
        std::vector<TimingPoint> timing;
        std::vector<OsuHit> hits;
    };

    bool parseOsuFile(const fs::path& file, ParsedOsu& out) {
        std::ifstream in(file);
        if (!in) return false;
        std::string line, section;
        bool firstLine = true;
        while (std::getline(in, line)) {
            if (firstLine) {
                firstLine = false;
                if (line.starts_with("\xEF\xBB\xBF")) line.erase(0, 3);
            }
            line = trim(line);
            if (line.empty() || line.starts_with("//")) continue;
            if (line.front() == '[' && line.back() == ']') {
                section = line.substr(1, line.size() - 2);
                continue;
            }
            if (section == "General" || section == "Metadata" || section == "Difficulty") {
                const auto colon = line.find(':');
                if (colon == std::string::npos) continue;
                const std::string k = trim(line.substr(0, colon));
                const std::string v = trim(line.substr(colon + 1));
                try {
                    if (section == "General") {
                        if (k == "AudioFilename") out.audioFilename = v;
                        else if (k == "Mode") out.mode = std::stoi(v);
                    } else if (section == "Metadata") {
                        if (k == "Title") out.title = v;
                        else if (k == "Artist") out.artist = v;
                        else if (k == "Version") out.version = v;
                        else if (k == "Source") out.source = v;
                        else if (k == "Tags") out.tags = v;
                        else if (k == "Creator") out.creator = v;
                    } else if (section == "Difficulty") {
                        if (k == "ApproachRate") out.ar = std::stof(v);
                        else if (k == "CircleSize") out.cs = std::stof(v);
                        else if (k == "OverallDifficulty") out.od = std::stof(v);
                        else if (k == "SliderMultiplier") out.sliderMult = std::stof(v);
                    }
                } catch (...) {}
            } else if (section == "Events") {
                const auto p = splitCsv(line);
                if (p.size() >= 3 && p[0] == "0" && p[1] == "0" && out.bgFile.empty()) {
                    std::string f = trim(p[2]);
                    if (f.size() >= 2 && f.front() == '"' && f.back() == '"') f = f.substr(1, f.size() - 2);
                    const std::string low = lowerStr(f);
                    if (low.ends_with(".jpg") || low.ends_with(".jpeg") || low.ends_with(".png") || low.ends_with(".bmp"))
                        out.bgFile = f;
                }
            } else if (section == "TimingPoints") {
                const auto p = splitCsv(line);
                if (p.size() >= 2) {
                    try {
                        TimingPoint tp;
                        tp.time = std::stod(p[0]);
                        tp.beatLength = std::stod(p[1]);
                        tp.uninherited = p.size() >= 7 ? (std::stoi(p[6]) == 1) : (tp.beatLength > 0);
                        if (std::isfinite(tp.time) && std::isfinite(tp.beatLength)) out.timing.push_back(tp);
                    } catch (...) {}
                }
            } else if (section == "HitObjects") {
                const auto p = splitCsv(line);
                if (p.size() >= 4) {
                    try {
                        OsuHit h;
                        h.x = std::stof(p[0]);
                        h.y = std::stof(p[1]);
                        h.time = std::stod(p[2]);
                        h.type = std::stoi(p[3]);
                        for (size_t i = 5; i < p.size(); i++) h.extra.push_back(p[i]);
                        if (std::isfinite(h.time) && h.time >= 0) out.hits.push_back(std::move(h));
                    } catch (...) {}
                }
            }
        }
        return out.mode == 0 && out.hits.size() >= 10 && !out.audioFilename.empty();
    }

    void timingAt(const std::vector<TimingPoint>& tps, double ms, double& beatLength, double& sv) {
        beatLength = 500;
        sv = 1.0;
        for (const TimingPoint& tp : tps) {
            if (tp.time > ms + 1.0) break;
            if (tp.uninherited && tp.beatLength > 0) {
                beatLength = tp.beatLength;
                sv = 1.0;
            } else if (!tp.uninherited && tp.beatLength < 0) {
                sv = std::clamp(-100.0 / tp.beatLength, 0.1, 10.0);
            }
        }
    }

    Beatmap buildBeatmap(const ParsedOsu& osu, const fs::path& audioPath, const fs::path& bgPath, float stars) {
        Beatmap m;
        const std::string artist = osu.artist.empty() ? "osu!" : osu.artist;
        const std::string title = osu.title.empty() ? "Song" : osu.title;
        const std::string ver = osu.version.empty() ? "Normal" : osu.version;
        if (stars > 0.f) {
            char sb[24];
            std::snprintf(sb, sizeof sb, "%.1f* ", stars);
            m.title = artist + " - " + title + " [" + sb + ver + "]";
        } else {
            m.title = artist + " - " + title + " [" + ver + "]";
        }
        m.video = audioPath.filename();
        if (!bgPath.empty()) m.background = bgPath.filename();

        // Accurate osu! AR -> ms, CS -> radius, OD -> hit windows
        const float rawApproach = osu.ar < 5.f ? 1200.f + 600.f * (5.f - osu.ar) / 5.f : 1200.f - 750.f * (osu.ar - 5.f) / 5.f;
        m.approach = std::round(std::clamp(rawApproach, 380.f, 1300.f));
        m.size = std::clamp(0.094f - osu.cs * 0.0068f, 0.048f, 0.088f);
        m.perfect = std::round(std::clamp(80.f - 5.f * osu.od, 30.f, 95.f));
        m.late = std::round(std::clamp(220.f - 10.f * osu.od, 110.f, 260.f));

        for (const TimingPoint& tp : osu.timing) {
            if (tp.uninherited && tp.beatLength > 0) {
                m.bpm = float(std::clamp(60000.0 / tp.beatLength, 30.0, 380.0));
                m.firstBeat = float(std::max(0.0, tp.time / 1000.0));
                break;
            }
        }
        m.division = 4;

        std::vector<Orb> raw;
        int comboIndex = 0;
        int comboNumber = 0;
        for (const OsuHit& h : osu.hits) {
            const bool newCombo = (h.type & 4) != 0 || comboNumber == 0;
            const int colorSkip = (h.type >> 4) & 7;
            if (newCombo) {
                if (comboNumber > 0) comboIndex = (comboIndex + 1 + colorSkip) % 8;
                comboNumber = 1;
            } else {
                comboNumber++;
            }

            const float vx = 0.2375f + (std::clamp(h.x, 0.f, 512.f) / 512.f) * 0.525f;
            const float vy = 0.15f + (std::clamp(h.y, 0.f, 384.f) / 384.f) * 0.70f;
            const double tSec = h.time / 1000.0;

            Orb o;
            o.time = tSec;
            o.x = vx;
            o.y = vy;
            o.comboIndex = comboIndex;
            o.comboNumber = std::clamp(comboNumber, 1, 99);

            if (h.type & 1) {
                o.type = OrbType::Tap;
                raw.push_back(o);
            } else if (h.type & 2) {
                int slides = 1;
                double length = 0;
                try {
                    if (h.extra.size() >= 2) slides = std::max(1, std::stoi(h.extra[1]));
                    if (h.extra.size() >= 3) length = std::stod(h.extra[2]);
                } catch (...) {}
                double bl = 500, sv = 1;
                timingAt(osu.timing, h.time, bl, sv);
                const double durMs = (length / (std::max(0.1, double(osu.sliderMult)) * 100.0 * sv)) * bl * slides;
                if (std::isfinite(durMs) && durMs >= 380.0) {
                    o.type = OrbType::Hold;
                    o.hold = float(std::round(std::clamp(durMs, 380.0, 4000.0)));
                } else {
                    o.type = OrbType::Tap;
                }
                raw.push_back(o);
            } else if (h.type & 8) {
                double endMs = h.time;
                try { if (!h.extra.empty()) endMs = std::stod(h.extra[0]); } catch (...) {}
                const double durMs = endMs - h.time;
                if (durMs >= 300.0) {
                    o.type = OrbType::Hold;
                    o.x = 0.5f;
                    o.y = 0.5f;
                    o.hold = float(std::round(std::clamp(durMs, 300.0, 4500.0)));
                    raw.push_back(o);
                }
            }
        }

        std::stable_sort(raw.begin(), raw.end(), [](const Orb& a, const Orb& b) { return a.time < b.time; });
        for (Orb o : raw) {
            if (!m.orbs.empty()) {
                Orb& prev = m.orbs.back();
                if (o.time - prev.time < 0.055) continue;
                if (prev.type == OrbType::Hold) {
                    const double prevEnd = prev.time + prev.hold / 1000.0;
                    if (o.time < prevEnd + 0.12) {
                        const double maxHold = (o.time - prev.time - 0.12) * 1000.0;
                        if (maxHold >= 240.0) prev.hold = float(std::round(maxHold));
                        else prev.type = OrbType::Tap;
                    }
                }
            }
            m.add(o);
        }
        return m;
    }
}

bool isAudioOnlyPath(const fs::path& path) {
    const std::string ext = lowerStr(textOf(path.extension()));
    return ext == ".mp3" || ext == ".wav" || ext == ".m4a" || ext == ".ogg" || ext == ".flac" || ext == ".aac";
}

bool extractZipArchive(const fs::path& archivePath, const fs::path& destDir, std::string& error) {
    std::error_code e;
    fs::create_directories(destDir, e);
    if (e) {
        error = "Could not create folder for archive";
        return false;
    }
    wchar_t sysDir[MAX_PATH]{};
    if (!GetSystemDirectoryW(sysDir, MAX_PATH)) {
        error = "System directory not found";
        return false;
    }
    const fs::path tar = fs::path(sysDir) / L"tar.exe";
    std::wstring cmd = L"\"" + tar.wstring() + L"\" -xf \"" + archivePath.wstring() + L"\" -C \"" + destDir.wstring() + L"\"";
    STARTUPINFOW si{};
    si.cb = sizeof si;
    PROCESS_INFORMATION pi{};
    if (!CreateProcessW(tar.c_str(), cmd.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW | BELOW_NORMAL_PRIORITY_CLASS, nullptr, destDir.c_str(), &si, &pi)) {
        error = "Could not start tar.exe to extract archive";
        return false;
    }
    CloseHandle(pi.hThread);
    DWORD code = 1;
    if (WaitForSingleObject(pi.hProcess, 120 * 1000) == WAIT_OBJECT_0) GetExitCodeProcess(pi.hProcess, &code);
    else TerminateProcess(pi.hProcess, 1);
    CloseHandle(pi.hProcess);
    if (code != 0) {
        error = "Could not extract archive";
        return false;
    }
    return true;
}

OszImportResult importOszBeatmap(const fs::path& oszPath, const fs::path& beatmapsRoot,
    const std::map<std::string, float>& starsByVersion) {
    OszImportResult res;
    std::error_code e;
    if (!fs::exists(oszPath, e)) {
        res.message = "File not found";
        return res;
    }

    const std::string baseName = sanitizeName(textOf(oszPath.stem()));
    fs::path destDir = beatmapsRoot / pathOf(baseName);
    if (fs::exists(destDir, e)) {
        // Re-import into same folder if it already exists or create a fresh one
        for (int n = 2; n < 50 && fs::exists(destDir, e); n++)
            destDir = beatmapsRoot / pathOf(baseName + " " + std::to_string(n));
    }

    if (!extractZipArchive(oszPath, destDir, res.message)) {
        fs::remove_all(destDir, e);
        return res;
    }

    for (fs::directory_iterator it(destDir, e), end; !e && it != end; it.increment(e)) {
        if (lowerStr(textOf(it->path().extension())) != ".osu") continue;
        ParsedOsu osu;
        if (!parseOsuFile(it->path(), osu)) continue;
        const fs::path audioPath = findSiblingCaseInsensitive(destDir, osu.audioFilename);
        if (audioPath.empty()) continue;
        const fs::path bgPath = findSiblingCaseInsensitive(destDir, osu.bgFile);

        float stars = 0.f;
        if (const auto itStar = starsByVersion.find(lowerStr(osu.version)); itStar != starsByVersion.end()) stars = itStar->second;
        Beatmap m = buildBeatmap(osu, audioPath, bgPath, stars);
        if (m.orbs.empty()) continue;
        const std::string bmFileName = sanitizeName(m.title) + ".beatmap";
        const fs::path bmPath = destDir / pathOf(bmFileName);
        if (saveBeatmap(bmPath, m)) {
            res.beatmapsCreated++;
            if (res.firstBeatmap.empty()) res.firstBeatmap = bmPath;
        }
    }

    if (res.beatmapsCreated == 0) {
        fs::remove_all(destDir, e);
        res.message = "No playable osu!standard beatmaps found in archive";
        return res;
    }

    res.ok = true;
    res.folder = destDir;
    res.message = "Imported " + std::to_string(res.beatmapsCreated) + " osu! beatmap" + (res.beatmapsCreated == 1 ? "" : "s");
    return res;
}
