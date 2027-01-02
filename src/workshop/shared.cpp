#include "workshop/shared.h"
#include <algorithm>
#include <array>
#include <sstream>

namespace workshop {

namespace {
    // How many bytes the letter at this place has; 0: it is not UTF-8.
    size_t letterAt(const std::string& s, size_t at) {
        const unsigned char c = static_cast<unsigned char>(s[at]);
        const size_t n = c < 0x80 ? 1 : c >= 0xC2 && c < 0xE0 ? 2 : c >= 0xE0 && c < 0xF0 ? 3 : c >= 0xF0 && c < 0xF5 ? 4 : 0;
        if (!n || at + n > s.size()) return 0;
        for (size_t k = 1; k < n; k++)
            if ((static_cast<unsigned char>(s[at + k]) & 0xC0) != 0x80) return 0;
        const unsigned char next = n > 1 ? static_cast<unsigned char>(s[at + 1]) : 0;
        if ((c == 0xE0 && next < 0xA0) || (c == 0xED && next > 0x9F) || (c == 0xF0 && next < 0x90) || (c == 0xF4 && next > 0x8F)) return 0;
        return n;
    }

    std::string lastName(const std::string& path) {
        const size_t bar = path.find_last_of("/\\:");
        return bar == std::string::npos ? path : path.substr(bar + 1);
    }

    // Without what Windows does not take in a name.
    std::string plain(const std::string& text) {
        std::string s = clean(text, 80);
        std::erase_if(s, [](char c) { return std::string("<>:\"/\\|?*").find(c) != std::string::npos; });
        while (!s.empty() && (s.back() == ' ' || s.back() == '.')) s.pop_back();
        while (!s.empty() && s.front() == ' ') s.erase(0, 1);
        return s;
    }
}

std::string clean(const std::string& text, size_t most, bool lines) {
    std::string out;
    for (size_t at = 0; at < text.size();) {
        const size_t n = letterAt(text, at);
        if (!n) {
            at++;
            continue;
        }
        const unsigned char c = static_cast<unsigned char>(text[at]);
        const bool control = (c < 32 && !(lines && c == '\n')) || c == 127 || (n == 2 && c == 0xC2 && static_cast<unsigned char>(text[at + 1]) < 0xA0);
        // the marks that turn the direction of a text around
        const std::string letter = text.substr(at, n);
        const bool turns = n == 3 && ((letter >= "\xE2\x80\xAA" && letter <= "\xE2\x80\xAE") || (letter >= "\xE2\x81\xA6" && letter <= "\xE2\x81\xA9"));
        at += n;
        if (control || turns) continue;
        if (out.size() + n > most) break;
        out += letter;
    }
    while (!out.empty() && (out.back() == ' ' || out.back() == '\n')) out.pop_back();
    return out;
}

std::string sharedSong(const std::string& text, const std::string& videoName) {
    static constexpr std::array kNumbers{"approach", "size", "perfect", "late", "bpm", "first_beat", "division", "start", "end", "tap", "hold"};
    if (text.size() > kLongestSong) return "";
    std::istringstream in(text);
    std::string line, title, video, rest;
    std::getline(in, line);
    if (line.starts_with("\xEF\xBB\xBF")) line.erase(0, 3);
    if (!line.starts_with("VALBEAT1")) return "";
    bool any = false;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        const size_t space = line.find(' ');
        if (space == std::string::npos) continue;
        const std::string name = line.substr(0, space), value = line.substr(space + 1);
        if (name == "title") title = clean(value, 200);
        else if (name == "video") video = plain(lastName(value));
        else if (std::find(kNumbers.begin(), kNumbers.end(), name) != kNumbers.end()
            && std::all_of(value.begin(), value.end(), [](char c) { return std::string("0123456789.-+e ").find(c) != std::string::npos; })) {
            rest += name + ' ' + value + '\n';
            any |= name == "tap" || name == "hold";
        }
    }
    if (!any) return "";
    if (!videoName.empty()) video = videoName;
    return "VALBEAT1\ntitle " + title + "\nvideo " + (video.empty() ? "video.mp4" : video) + '\n' + rest;
}

int orbsOf(const std::string& song) {
    std::istringstream in(song);
    int n = 0;
    for (std::string line; std::getline(in, line);) n += line.starts_with("tap ") || line.starts_with("hold ");
    return n;
}

std::string videoOf(const std::string& song) {
    std::istringstream in(song);
    for (std::string line; std::getline(in, line);)
        if (line.starts_with("video ")) return line.substr(6);
    return "";
}

// The word in front keeps it away from the names of devices, such as CON.
std::string fileName(const std::string& title) {
    const std::string s = plain(title);
    return "Workshop " + (s.empty() ? "song" : s);
}

}
