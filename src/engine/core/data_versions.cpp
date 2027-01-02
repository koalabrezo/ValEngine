#include "engine/core/data_versions.h"
#include "data_versions_text.h"
#include <algorithm>
#include <fstream>
#include <sstream>

namespace fs = std::filesystem;

namespace {
    // "*" is any name, inside one folder
    bool fits(const char* pattern, const char* name) {
        if (!*pattern) return !*name;
        if (*pattern != '*') return *pattern == *name && fits(pattern + 1, name + 1);
        for (;; name++) {
            if (fits(pattern + 1, name)) return true;
            if (!*name || *name == '/') return false;
        }
    }
}

DataVersions::DataVersions(const std::string& text) {
    std::istringstream all(text);
    for (std::string line; std::getline(all, line);) {
        std::istringstream words(line);
        std::string name;
        int number = 0;
        if (line.starts_with("#") || !(words >> name) || name == "extractor" || !(words >> number)) continue;
        lines_.emplace_back(name, number);
    }
}

const DataVersions& DataVersions::current() {
    static const DataVersions ours(kDataVersionsText);
    return ours;
}

int DataVersions::of(const std::string& name) const {
    int sum = 0;
    for (const auto& [pattern, number] : lines_)
        if (fits(pattern.c_str(), name.c_str())) sum += number;
    return sum;
}

int DataVersions::madeWith(const fs::path& file) {
    int number = 0;
    auto versionFile = file;
    versionFile += L".version";
    return std::ifstream(versionFile) >> number ? number : 1;
}

bool DataVersions::isOld(const fs::path& data, const std::string& name) const {
    std::error_code e;
    const fs::path file = data / std::u8string(name.begin(), name.end());
    return madeWith(file) < of(name) && fs::exists(file, e);
}

std::vector<std::string> DataVersions::old(const fs::path& data) const {
    std::vector<std::string> r;
    for (const char* folder : {"", "hands/", "icons/", "agents/", "surfaces/", "banners/", "voices/"}) {
        std::error_code e;
        for (fs::directory_iterator i(data / folder, e), end; !e && i != end; i.increment(e)) {
            if (!i->is_regular_file(e)) continue;
            const std::u8string file = i->path().filename().u8string();
            const std::string name = folder + std::string(file.begin(), file.end());
            // what an enemy says is read with the rest of the agent
            if (name.find(".enemy.") == name.npos && isOld(data, name)) r.push_back(name);
        }
    }
    std::sort(r.begin(), r.end());
    return r;
}
