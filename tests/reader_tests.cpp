// The same executable, in an isolated test folder, doubles as a tiny reader.
// No installation, game content or configuration is required.
#include "game/weapons/skins.h"
#include <windows.h>
#include <cstdio>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>

namespace fs = std::filesystem;

static int child(int argc, wchar_t** argv) {
    if (argc == 3 && std::wstring_view(argv[1]) == L"skin-session") {
        const fs::path data = argv[2];
        std::cout << 'R' << std::flush;
        int reads = 0;
        for (std::string line; std::getline(std::cin, line);) {
            if (line == "crash\tlevel") return 3;
            if (line == "wait\tlevel") { Sleep(30000); return 4; }
            std::cout << 'B' << std::flush;
            std::ofstream(data / "read.log") << ++reads << " " << line << "\n";
            std::cout << (line == "bad\tlevel" ? '2' : '1') << std::flush;
        }
        return 0;
    }
    if (argc == 5 && std::wstring_view(argv[1]) == L"skin") {
        std::cout << "single\n";
        return 0;
    }
    return 2;
}

static void expect(bool ok, const char* what) {
    if (!ok) throw std::runtime_error(what);
}

static void check(GameReader& r, const char* name, int result, const char* line) {
    const std::vector<std::string> args{"skin", "unused.weapon", name, "level"};
    expect(r.init(args), "could not send a job");
    expect(r.running() && !r.init(args), "accepted a second job while busy");
    const auto until = GetTickCount64() + 10000;
    int next = 0;
    do {
        Sleep(5);
        next = r.check();
    } while (!next && GetTickCount64() < until);
    expect(next == result && r.result() == result, "wrong result or timeout");
    expect(!r.running() && r.check() == -1, "reader did not go idle");
    expect(r.log().size() == 1 && r.log()[0] == line, "wrong or stale per-request log");
}

int wmain(int argc, wchar_t** argv) {
    if (argc > 1) return child(argc, argv);
    const auto folder = fs::current_path() / (L"reader test \u03b1 " + std::to_wstring(GetCurrentProcessId()));
    try {
        fs::create_directories(folder);
        GameReader r(folder);
        expect(r.available(), "test fixture was not found");
        r.prepareSkins(true, 1);
        expect(!r.running(), "warming counts as a request");
        check(r, "first", 1, "1 first\tlevel");
        check(r, "second", 1, "2 second\tlevel");
        check(r, "bad", 2, "3 bad\tlevel");
        r.prepareSkins(false, 2);
        r.prepareSkins(true, 3);
        check(r, "crash", 1, "single");
        r.prepareSkins(false, 4);
        r.prepareSkins(true, 5);
        check(r, "restart", 1, "1 restart\tlevel");
        r.prepareSkins(false, 6);
        r.prepareSkins(false, 36);
        check(r, "closed", 1, "single");
        r.prepareSkins(true, 37);
        expect(r.init({"skin", "unused.weapon", "wait", "level"}), "could not start slow read");
        r.stop();
        expect(!r.running() && r.check() == -1, "stop left the reader busy");
        fs::remove(folder / "skin-session.log");
        fs::remove(folder / "read.log");
        fs::remove(folder);
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
    return 0;
}
