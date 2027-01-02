#include "game/settings/env_file.h"
#include <fstream>

// VAL_AES_KEY with something after it, read as Settings.cs of the extractor does.
static bool hasKey(const std::filesystem::path& file) {
    constexpr const char* kSpaces = " \t\r";
    std::ifstream in(file);
    for (std::string line; std::getline(in, line);) {
        const size_t from = line.find_first_not_of(kSpaces), equals = line.find('=');
        if (from == line.npos || equals == line.npos || equals <= from) continue;
        const std::string name = line.substr(from, line.find_last_not_of(kSpaces, equals - 1) + 1 - from);
        if (name == "VAL_AES_KEY" && line.find_first_not_of(" \t\r\"", equals + 1) != line.npos) return true;
    }
    return false;
}

std::string misnamedEnvFile(const std::filesystem::path& folder) {
    std::error_code e;
    if (std::filesystem::is_regular_file(folder / ".env", e)) return {};
    for (const char* name : {".env.txt", ".env.example.txt"})
        if (std::filesystem::is_regular_file(folder / name, e)) return name;
    return hasKey(folder / ".env.example") ? ".env.example" : "";
}
