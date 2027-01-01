#include "game/weapons/buddy.h"
#include <fstream>

std::vector<BuddyInfo> loadBuddies(const std::filesystem::path& folder) {
    std::vector<BuddyInfo> r;
    std::ifstream f((folder / L"list.txt").c_str());
    for (std::string l; std::getline(f, l);) {
        if (!l.empty() && l.back() == '\r') l.pop_back();
        std::string parts[4];
        size_t at = 0;
        int n = 0;
        while (n < 4) {
            const size_t t = l.find('\t', at);
            parts[n++] = l.substr(at, t == l.npos ? t : t - at);
            if (t == l.npos) break;
            at = t + 1;
        }
        if (n >= 3 && !parts[1].empty()) r.push_back({parts[0], parts[1], parts[2], n > 3 ? parts[3] : "normal"});
    }
    return r;
}

std::filesystem::path buddyFile(const std::filesystem::path& folder, const BuddyInfo& b) {
    return folder / (b.file + ".buddy");
}
