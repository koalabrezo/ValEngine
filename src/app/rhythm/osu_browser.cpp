#include "app/rhythm/osu_browser.h"
#include "app/rhythm/osu_import.h"
#include "game/rhythm/beatmap.h"
#include "game/ui/language.h"
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <winhttp.h>
#include <shellapi.h>
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <fstream>
#include <memory>
#include <thread>

namespace fs = std::filesystem;

namespace {
    struct CloseH { void operator()(void* h) const { WinHttpCloseHandle(h); } };
    using Handle = std::unique_ptr<void, CloseH>;

    std::string urlEncode(const std::string& s) {
        static const char kHex[] = "0123456789ABCDEF";
        std::string out;
        for (unsigned char c : s) {
            if (std::isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~') out.push_back(char(c));
            else if (c == ' ') out += "%20";
            else {
                out.push_back('%');
                out.push_back(kHex[c >> 4]);
                out.push_back(kHex[c & 15]);
            }
        }
        return out;
    }

    bool httpGet(const std::wstring& host, const std::wstring& path, std::string* bodyOut, const fs::path* fileOut,
        const std::atomic<bool>& cancel, std::atomic<uint64_t>* bytesOut) {
        const Handle session(WinHttpOpen(L"ValEngine-OsuMod/1.0", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, nullptr, nullptr, 0));
        if (!session) return false;
        WinHttpSetTimeouts(session.get(), 15000, 15000, 20000, 30000);
        const Handle conn(WinHttpConnect(session.get(), host.c_str(), INTERNET_DEFAULT_HTTPS_PORT, 0));
        if (!conn) return false;
        const Handle req(WinHttpOpenRequest(conn.get(), L"GET", path.c_str(), nullptr, nullptr, nullptr, WINHTTP_FLAG_SECURE));
        if (!req) return false;
        DWORD redirects = WINHTTP_OPTION_REDIRECT_POLICY_ALWAYS;
        WinHttpSetOption(req.get(), WINHTTP_OPTION_REDIRECT_POLICY, &redirects, sizeof redirects);
        if (!WinHttpSendRequest(req.get(), nullptr, 0, nullptr, 0, 0, 0) || !WinHttpReceiveResponse(req.get(), nullptr)) return false;
        DWORD status = 0, sz = sizeof status;
        if (!WinHttpQueryHeaders(req.get(), WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, nullptr, &status, &sz, nullptr) || status != 200)
            return false;

        std::ofstream outFile;
        if (fileOut) {
            outFile.open(*fileOut, std::ios::binary | std::ios::trunc);
            if (!outFile) return false;
        }
        std::vector<char> buf(65536);
        uint64_t total = 0;
        constexpr uint64_t kMaxBytes = 150ull << 20;  // 150 MB safety cap
        while (!cancel) {
            DWORD got = 0;
            if (!WinHttpReadData(req.get(), buf.data(), DWORD(buf.size()), &got)) return false;
            if (got == 0) return true;
            total += got;
            if (total > kMaxBytes) return false;
            if (bytesOut) bytesOut->store(total);
            if (bodyOut) bodyOut->append(buf.data(), got);
            if (fileOut) {
                outFile.write(buf.data(), got);
                if (!outFile) return false;
            }
        }
        return false;
    }

    // Minimal JSON helpers for parsing catboy.best /api/v2/search array cleanly without external dependencies.
    size_t skipWs(const std::string& s, size_t i) {
        while (i < s.size() && (s[i] == ' ' || s[i] == '\t' || s[i] == '\r' || s[i] == '\n')) i++;
        return i;
    }

    bool parseJsonString(const std::string& s, size_t& i, std::string& out) {
        if (i >= s.size() || s[i] != '"') return false;
        i++;
        out.clear();
        while (i < s.size()) {
            char c = s[i++];
            if (c == '"') return true;
            if (c == '\\' && i < s.size()) {
                char e = s[i++];
                if (e == '"' || e == '\\' || e == '/') out.push_back(e);
                else if (e == 'n') out.push_back(' ');
                else if (e == 'u' && i + 4 <= s.size()) { i += 4; }
            } else {
                out.push_back(c);
            }
        }
        return false;
    }

    size_t skipJsonValue(const std::string& s, size_t i) {
        i = skipWs(s, i);
        if (i >= s.size()) return i;
        if (s[i] == '"') {
            std::string dummy;
            parseJsonString(s, i, dummy);
            return i;
        }
        if (s[i] == '{' || s[i] == '[') {
            const char open = s[i], close = open == '{' ? '}' : ']';
            int depth = 0;
            bool inStr = false;
            while (i < s.size()) {
                const char c = s[i++];
                if (inStr) {
                    if (c == '\\') i++;
                    else if (c == '"') inStr = false;
                } else {
                    if (c == '"') inStr = true;
                    else if (c == open) depth++;
                    else if (c == close && --depth == 0) return i;
                }
            }
            return i;
        }
        while (i < s.size() && s[i] != ',' && s[i] != '}' && s[i] != ']' && s[i] != ' ' && s[i] != '\n' && s[i] != '\r') i++;
        return i;
    }

    bool extractTopField(const std::string& obj, const std::string& key, std::string& rawVal) {
        size_t i = skipWs(obj, 0);
        if (i >= obj.size() || obj[i] != '{') return false;
        i++;
        while (i < obj.size()) {
            i = skipWs(obj, i);
            if (i >= obj.size() || obj[i] == '}') break;
            std::string k;
            if (!parseJsonString(obj, i, k)) break;
            i = skipWs(obj, i);
            if (i >= obj.size() || obj[i] != ':') break;
            i = skipWs(obj, i + 1);
            const size_t valStart = i;
            const size_t valEnd = skipJsonValue(obj, i);
            if (k == key) {
                rawVal = obj.substr(valStart, valEnd - valStart);
                return true;
            }
            i = skipWs(obj, valEnd);
            if (i < obj.size() && obj[i] == ',') i++;
        }
        return false;
    }

    std::string unquote(const std::string& raw) {
        size_t i = 0;
        std::string out;
        return parseJsonString(raw, i, out) ? out : raw;
    }

    std::vector<std::string> splitJsonArrayObjects(const std::string& arr) {
        std::vector<std::string> out;
        size_t i = skipWs(arr, 0);
        if (i >= arr.size() || arr[i] != '[') return out;
        i++;
        while (i < arr.size()) {
            i = skipWs(arr, i);
            if (i >= arr.size() || arr[i] == ']') break;
            const size_t start = i;
            const size_t end = skipJsonValue(arr, i);
            if (start < end && arr[start] == '{') out.push_back(arr.substr(start, end - start));
            i = skipWs(arr, end);
            if (i < arr.size() && arr[i] == ',') i++;
        }
        return out;
    }
}

void OsuBrowser::init(const fs::path& beatmapsRoot) {
    root_ = beatmapsRoot;
    didInitial_ = false;
}

OsuBrowser::~OsuBrowser() {
    cancel_ = true;
}

bool OsuBrowser::consumeImported(fs::path& firstBeatmap) {
    const std::lock_guard g(lock_);
    if (!importedReady_) return false;
    importedReady_ = false;
    firstBeatmap = lastImported_;
    return true;
}

void OsuBrowser::startSearch(const std::string& query) {
    {
        const std::lock_guard g(lock_);
        if (searching_) return;
        searching_ = true;
        status_ = "Searching osu! beatmaps...";
    }
    std::thread([this, query] {
        std::string path = "/api/v2/search?mode=0&status=1&limit=20";
        if (!query.empty()) path += "&query=" + urlEncode(query);
        const std::wstring wpath(path.begin(), path.end());
        std::string body;
        const bool ok = httpGet(L"catboy.best", wpath, &body, nullptr, cancel_, nullptr);
        std::vector<Item> parsed;
        if (ok) {
            for (const std::string& obj : splitJsonArrayObjects(body)) {
                Item it;
                std::string v;
                try {
                    if (extractTopField(obj, "id", v)) it.id = std::stoi(v);
                    if (extractTopField(obj, "artist", v)) it.artist = unquote(v);
                    if (extractTopField(obj, "title", v)) it.title = unquote(v);
                    if (extractTopField(obj, "creator", v)) it.creator = unquote(v);
                    if (extractTopField(obj, "video", v)) it.hasVideo = (v == "true");
                    if (extractTopField(obj, "beatmaps", v)) {
                        float lo = 99.f, hi = 0.f;
                        int cnt = 0;
                        for (const std::string& bm : splitJsonArrayObjects(v)) {
                            std::string mInt, sr, ver;
                            if (extractTopField(bm, "mode_int", mInt) && mInt != "0") continue;
                            if (extractTopField(bm, "difficulty_rating", sr)) {
                                const float s = std::stof(sr);
                                lo = std::min(lo, s);
                                hi = std::max(hi, s);
                                cnt++;
                                if (extractTopField(bm, "version", ver)) {
                                    std::string lv = unquote(ver);
                                    for (char& ch : lv) ch = char(std::tolower(static_cast<unsigned char>(ch)));
                                    it.starsByVersion[lv] = s;
                                }
                            }
                        }
                        it.diffs = cnt;
                        it.minStar = cnt ? lo : 0.f;
                        it.maxStar = cnt ? hi : 0.f;
                    }
                } catch (...) {}
                if (it.id > 0 && it.diffs > 0) parsed.push_back(std::move(it));
            }
        }
        if (cancel_) return;
        const std::lock_guard g(lock_);
        searching_ = false;
        if (!ok) {
            status_ = "Could not reach osu! mirror (check internet)";
        } else {
            results_ = std::move(parsed);
            status_ = results_.empty() ? "No ranked osu!standard maps found" : std::to_string(results_.size()) + " beatmapsets found";
        }
    }).detach();
}

void OsuBrowser::startDownload(const Item& item) {
    {
        const std::lock_guard g(lock_);
        if (downloadingId_ != 0) return;
        downloadingId_ = item.id;
        downloadingName_ = item.artist + " - " + item.title;
        downloadedBytes_ = 0;
        status_ = "Downloading " + downloadingName_ + "...";
    }
    const int id = item.id;
    const std::string label = item.artist + " - " + item.title;
    const auto starsMap = item.starsByVersion;
    const fs::path root = root_;
    std::thread([this, id, label, starsMap, root] {
        std::error_code e;
        fs::create_directories(root, e);
        const fs::path tmpOsz = root / pathOf("_dl_" + std::to_string(id) + ".osz");
        const std::wstring wpath = L"/d/" + std::to_wstring(id);
        const bool ok = httpGet(L"catboy.best", wpath, nullptr, &tmpOsz, cancel_, &downloadedBytes_);
        std::string msg;
        fs::path firstBm;
        bool imported = false;
        if (ok && !cancel_) {
            const OszImportResult res = importOszBeatmap(tmpOsz, root, starsMap);
            imported = res.ok;
            firstBm = res.firstBeatmap;
            msg = res.ok ? (label + ": " + res.message + " (open SONGS to play!)") : ("Import failed: " + res.message);
        } else {
            msg = "Download failed for " + label;
        }
        fs::remove(tmpOsz, e);
        if (cancel_) return;
        const std::lock_guard g(lock_);
        downloadingId_ = 0;
        downloadingName_.clear();
        status_ = msg;
        if (imported) {
            importedReady_ = true;
            lastImported_ = firstBm;
        }
    }).detach();
}

bool OsuBrowser::draw(MenuKit& kit) {
    if (!didInitial_) {
        didInitial_ = true;
        startSearch("");
    }

    bool busySearch = false;
    int dlId = 0;
    std::string status;
    std::vector<Item> items;
    {
        const std::lock_guard g(lock_);
        busySearch = searching_;
        dlId = downloadingId_;
        status = status_;
        items = results_;
    }

    if (dlId != 0) {
        char mb[64];
        std::snprintf(mb, sizeof mb, "Downloading... %.1f MB", double(downloadedBytes_.load()) / (1024.0 * 1024.0));
        status = mb;
    }

    if (kit.side(tr("SEARCH OSU! MAPS"), MenuKit::Look::Main, !busySearch)) startSearch(query_);
    if (kit.side(tr("POPULAR MAPS"), MenuKit::Look::Plain, !busySearch)) {
        query_[0] = 0;
        startSearch("");
    }
    if (kit.side(tr("ANIME OPENINGS"), MenuKit::Look::Plain, !busySearch)) {
        std::snprintf(query_, sizeof query_, "%s", "anime tv size");
        startSearch(query_);
    }
    if (kit.side(tr("OPEN OSU.PPY.SH"))) {
        ShellExecuteW(nullptr, L"open", L"https://osu.ppy.sh/beatmapsets", nullptr, nullptr, SW_SHOW);
    }
    if (!status.empty()) kit.sideText(status);

    kit.beginList("osu_browser", MenuKit::kUnderSubtabs);
    kit.section(tr("DOWNLOAD OSU! BEATMAPS"));
    kit.note(tr("Search any osu! beatmapset and download it directly into SONGS (all difficulties included)."));
    if (kit.text(tr("Search"), query_, sizeof query_, "Brave Shine, Chikatto Chika Chika, Harumachi Clover...")) {
        // live typing
    }
    kit.dropdown(tr("Filter by Stars"), starFilter_, {tr("All Stars"), tr("Chill (1* - 3.5*)"), tr("Medium (3.5* - 5.5*)"), tr("Hard (5.5*+)")},
        tr("Every downloaded map automatically tags each difficulty with its exact star rating in SONGS."));
    if (ImGui::IsKeyPressed(ImGuiKey_Enter) && !busySearch) startSearch(query_);

    kit.section(tr("RESULTS"));
    if (items.empty() && !busySearch) kit.note(tr("No results yet. Type a song name and click SEARCH OSU! MAPS."));
    for (const Item& it : items) {
        if (starFilter_ == 1 && it.minStar > 3.5f) continue;
        if (starFilter_ == 2 && (it.maxStar < 3.5f || it.minStar > 5.5f)) continue;
        if (starFilter_ == 3 && it.maxStar < 5.5f) continue;
        ImGui::PushID(it.id);
        char det[128];
        std::snprintf(det, sizeof det, "%.1f* - %.1f*  (%d diffs)  by %s", it.minStar, it.maxStar, it.diffs, it.creator.c_str());
        const unsigned off = dlId != 0 ? 1u : 0u;
        if (kit.actions(it.artist + " - " + it.title, det, {dlId == it.id ? tr("DOWNLOADING") : tr("DOWNLOAD")}, off) == 0) {
            startDownload(it);
        }
        ImGui::PopID();
    }
    kit.endList();

    fs::path dummy;
    return consumeImported(dummy);
}
