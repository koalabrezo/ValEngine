// The .env file saved with another name, which the setup screen names.
#include "game/settings/env_file.h"
#include "own_temp.h"
#include <cstdio>
#include <fstream>
#include <initializer_list>
#include <utility>

static int failures = 0;

// What is found in a folder with only these files.
static void expect(const char* name, std::initializer_list<std::pair<const char*, const char*>> files, const std::string& expected) {
    const auto folder = ownTemp("valengine_env_file_tests");
    std::filesystem::remove_all(folder);
    std::filesystem::create_directories(folder);
    for (const auto& [file, content] : files) std::ofstream(folder / file, std::ios::binary) << content;
    const std::string found = misnamedEnvFile(folder);
    std::filesystem::remove_all(folder);
    const bool ok = found == expected;
    std::printf("%s %s: \"%s\"\n", ok ? "ok   " : "FAIL", name, found.c_str());
    failures += !ok;
}

int main() {
    constexpr const char* kEmpty = "# AES key\r\nVAL_AES_KEY=\r\nVAL_MAPPINGS=local/valorant.usmap\r\n";
    constexpr const char* kFilled = "# AES key\r\nVAL_AES_KEY = something\r\nVAL_MAPPINGS=local/valorant.usmap\r\n";
    constexpr const char* kCommented = "#VAL_AES_KEY=something\r\nVAL_AES_KEY=  \r\n";

    expect("a folder without any of them", {}, "");
    expect("the example as it comes", {{".env.example", kEmpty}}, "");
    expect("a key in a comment of the example", {{".env.example", kCommented}}, "");
    expect("the key written in the example", {{".env.example", kFilled}}, ".env.example");
    expect("saved by Notepad", {{".env.example", kEmpty}, {".env.txt", kFilled}}, ".env.txt");
    expect("saved by Notepad, still without the key", {{".env.example", kEmpty}, {".env.txt", kEmpty}}, ".env.txt");
    expect("the example saved by Notepad", {{".env.example.txt", kFilled}}, ".env.example.txt");
    expect("the right one is there", {{".env", kEmpty}, {".env.txt", kFilled}, {".env.example", kFilled}}, "");

    std::printf("%d failures\n", failures);
    return failures != 0;
}
