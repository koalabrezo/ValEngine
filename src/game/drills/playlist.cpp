#include "game/drills/playlist.h"
#include "engine/core/safe_file.h"
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <fstream>
#include <sstream>

static constexpr const char* kHeader = "playlist 1";

namespace {
    std::string trim(const std::string& s) {
        const size_t a = s.find_first_not_of(" \t\r\n");
        if (a == std::string::npos) return "";
        const size_t b = s.find_last_not_of(" \t\r\n");
        return s.substr(a, b - a + 1);
    }

    std::string cleanLine(std::string s, size_t limit) {
        for (char& c : s)
            if (static_cast<unsigned char>(c) < 32) c = ' ';
        s = trim(s);
        if (s.size() > limit) s.resize(limit);
        return s;
    }

    std::string lower(std::string s) {
        for (char& c : s) c = char(std::tolower(static_cast<unsigned char>(c)));
        return s;
    }
}

bool isSafeFilename(const std::string& name) {
    if (name.empty() || name.size() > 180) return false;
    if (name == "." || name == ".." || name.find("..") != std::string::npos) return false;
    for (const char c : name) {
        if (static_cast<unsigned char>(c) < 32) return false;
        if (c == '/' || c == '\\' || c == ':' || c == '*' || c == '?' || c == '"' || c == '<' || c == '>' || c == '|') return false;
    }
    return true;
}

bool Playlist::settle() {
    title = cleanLine(title, 60);
    if (title.empty()) title = "Playlist";
    std::vector<PlaylistStep> clean;
    clean.reserve(std::min(steps.size(), size_t(kMostSteps)));
    for (PlaylistStep s : steps) {
        s.map = cleanLine(s.map, 64);
        s.drill = cleanLine(s.drill, 180);
        s.seconds = std::clamp(s.seconds, 0, kMaxSeconds);
        if (!isSafeFilename(s.map)) continue;
        if (s.deathmatch) {
            s.drill.clear();
        } else if (!isSafeFilename(s.drill)) {
            continue;
        }
        clean.push_back(std::move(s));
        if (clean.size() >= size_t(kMostSteps)) break;
    }
    steps = std::move(clean);
    return true;
}

bool loadPlaylist(Playlist& out, const std::filesystem::path& file) {
    std::ifstream in(file);
    std::string line;
    if (!std::getline(in, line) || !line.starts_with(kHeader)) return false;
    Playlist p;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty() || line[0] == '#') continue;
        if (line.starts_with("title ")) {
            p.title = trim(line.substr(6));
            continue;
        }
        if (line.starts_with("step ")) {
            // Format: step <map>\t<drill_file_or_deathmatch>\t<seconds>
            const std::string rest = line.substr(5);
            std::vector<std::string> parts;
            std::stringstream ss(rest);
            for (std::string part; std::getline(ss, part, '\t');) parts.push_back(trim(part));
            if (parts.size() < 2) continue;
            PlaylistStep st;
            st.map = parts[0];
            if (lower(parts[1]) == "deathmatch") {
                st.deathmatch = true;
            } else {
                st.drill = parts[1];
            }
            if (parts.size() >= 3) {
                try {
                    st.seconds = std::stoi(parts[2]);
                } catch (...) {
                    st.seconds = 0;
                }
            }
            p.steps.push_back(std::move(st));
        }
    }
    if (!p.settle()) return false;
    out = std::move(p);
    return true;
}

bool savePlaylist(const Playlist& playlist, const std::filesystem::path& file) {
    Playlist copy = playlist;
    if (!copy.settle()) return false;
    std::error_code e;
    std::filesystem::create_directories(file.parent_path(), e);
    std::filesystem::path fresh = file;
    fresh.replace_extension(".tmp");
    std::ofstream out(fresh, std::ios::binary);
    if (!out) return false;
    out << kHeader << '\n';
    out << "title " << copy.title << '\n';
    for (const PlaylistStep& s : copy.steps)
        out << "step " << s.map << '\t' << (s.deathmatch ? "deathmatch" : s.drill) << '\t' << s.seconds << '\n';
    out.close();
    return out && settleFile(fresh, file);
}

std::vector<SavedPlaylist> savedPlaylists(const std::filesystem::path& folder) {
    std::vector<SavedPlaylist> r;
    std::error_code e;
    for (const auto& f : std::filesystem::directory_iterator(folder, e)) {
        if (!f.is_regular_file(e) || f.path().extension() != L".playlist") continue;
        Playlist p;
        if (!loadPlaylist(p, f.path())) continue;
        r.push_back({f.path(), p.title, p.steps.size()});
    }
    std::sort(r.begin(), r.end(), [](const SavedPlaylist& a, const SavedPlaylist& b) {
        const std::string la = lower(a.title), lb = lower(b.title);
        return la != lb ? la < lb : a.file < b.file;
    });
    return r;
}

std::filesystem::path newPlaylistFile(const std::filesystem::path& folder, const std::string& title) {
    std::string slug;
    for (const char c : lower(title))
        if (std::isalnum(static_cast<unsigned char>(c))) slug += c;
        else if (!slug.empty() && slug.back() != '-') slug += '-';
    while (!slug.empty() && slug.back() == '-') slug.pop_back();
    if (slug.empty()) slug = "playlist";
    if (slug.size() > 36) slug.resize(36);
    std::error_code e;
    std::filesystem::path p = folder / (slug + ".playlist");
    for (int n = 2; std::filesystem::exists(p, e); n++) p = folder / (slug + "-" + std::to_string(n) + ".playlist");
    return p;
}

std::string formatPlaylistTime(int seconds) {
    if (seconds <= 0) return "";
    char b[24];
    std::snprintf(b, sizeof b, "%d:%02d", seconds / 60, seconds % 60);
    return b;
}

void PlaylistRun::start(const std::filesystem::path& path, const Playlist& pl, size_t at) {
    file = path;
    playlist = pl;
    index = playlist.steps.empty() ? 0 : std::min(at, playlist.steps.size() - 1);
}

bool PlaylistRun::advance() {
    if (!hasNext()) return false;
    index++;
    return true;
}

bool PlaylistRun::back() {
    if (!hasPrev()) return false;
    index--;
    return true;
}

bool PlaylistRun::jump(size_t to) {
    if (to >= playlist.steps.size()) return false;
    index = to;
    return true;
}

void PlaylistRun::stop() {
    file.clear();
    playlist = {};
    index = 0;
}
