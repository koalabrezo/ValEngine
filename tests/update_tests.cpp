// New versions, without the network: a server in this program takes the place of GitHub, and a small program the place of the game.
//   update_tests <launcher> <fake game>
#include "engine/core/data_versions.h"
#include "update/install.h"
#include "update/updater.h"
#include "own_temp.h"
#include <winsock2.h>
#include <windows.h>
#include <atomic>
#include <cstdio>
#include <fstream>
#include <functional>
#include <map>
#include <mutex>
#include <sstream>
#include <thread>

namespace fs = std::filesystem;
using update::Updater;

static int failures = 0;
static void check(bool ok, const char* what) {
    if (!ok) failures++;
    std::printf("%s %s\n", ok ? "ok  " : "FAIL", what);
    std::fflush(stdout);
}

static void write(const fs::path& file, const std::string& text) {
    fs::create_directories(file.parent_path());
    std::ofstream(file, std::ios::binary) << text;
}

static std::string read(const fs::path& file) {
    std::stringstream s;
    s << std::ifstream(file, std::ios::binary).rdbuf();
    return s.str();
}

static void crc(uint32_t& c, const std::string& s) {
    for (const unsigned char b : s) {
        c ^= b;
        for (int k = 0; k < 8; k++) c = c >> 1 ^ (c & 1 ? 0xEDB88320u : 0);
    }
}

// A .zip that compresses nothing, and accepts any name.
static std::string zip(const std::map<std::string, std::string>& files) {
    std::string out, list;
    const auto put = [](std::string& to, uint32_t v, int bytes) { for (int k = 0; k < bytes; k++) to += char(v >> 8 * k); };
    for (const auto& [name, text] : files) {
        uint32_t c = ~0u;
        crc(c, text);
        const auto common = [&](std::string& to) {
            put(to, 20, 2), put(to, 0, 2), put(to, 0, 2), put(to, 0, 2), put(to, 0x21, 2), put(to, ~c, 4);
            put(to, uint32_t(text.size()), 4), put(to, uint32_t(text.size()), 4), put(to, uint32_t(name.size()), 2), put(to, 0, 2);
        };
        const auto at = uint32_t(out.size());
        put(list, 0x02014b50, 4), put(list, 20, 2), common(list), put(list, 0, 2), put(list, 0, 2), put(list, 0, 2), put(list, 0, 4), put(list, at, 4);
        list += name;
        put(out, 0x04034b50, 4), common(out);
        out += name + text;
    }
    const auto at = uint32_t(out.size());
    out += list;
    put(out, 0x06054b50, 4), put(out, 0, 4), put(out, uint32_t(files.size()), 2), put(out, uint32_t(files.size()), 2), put(out, uint32_t(list.size()), 4), put(out, at, 4), put(out, 0, 2);
    return out;
}

struct Server {
    std::map<std::string, std::string> files;
    std::atomic<int> asked = 0, packages = 0, cut = 0, slow = 0;  // cut: closes in the middle of a package; slow: milliseconds between its parts
    std::string request;  // the last one
    std::mutex lock;
    SOCKET listener = INVALID_SOCKET;
    int port = 0;
    std::thread thread;

    Server() {
        WSADATA w;
        WSAStartup(MAKEWORD(2, 2), &w);
        listener = socket(AF_INET, SOCK_STREAM, 0);
        sockaddr_in a{};
        a.sin_family = AF_INET;
        a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        int n = sizeof a;
        bind(listener, reinterpret_cast<sockaddr*>(&a), n);
        getsockname(listener, reinterpret_cast<sockaddr*>(&a), &n);
        port = ntohs(a.sin_port);
        listen(listener, 8);
        thread = std::thread([this] {
            for (SOCKET s; (s = accept(listener, nullptr, nullptr)) != INVALID_SOCKET;) answer(s);
        });
    }
    ~Server() {
        closesocket(listener);
        thread.join();
    }
    std::string url() const { return "http://127.0.0.1:" + std::to_string(port); }
    void answer(SOCKET s) {
        std::string text;
        char b[2048];
        while (text.find("\r\n\r\n") == text.npos) {
            const int n = recv(s, b, sizeof b, 0);
            if (n <= 0) break;
            text.append(b, size_t(n));
        }
        std::string path, body;
        std::istringstream(text.substr(text.find(' ') + 1)) >> path;
        bool found = false;
        {
            const std::lock_guard hold(lock);
            request = text;
            if (const auto f = files.find(path); f != files.end()) body = f->second, found = true;
        }
        asked++;
        const bool isPackage = path.starts_with("/download/");
        packages += isPackage;
        const std::string head = (found ? "HTTP/1.1 200 OK" : "HTTP/1.1 404 Not Found") + std::string("\r\nConnection: close\r\nContent-Length: ") + std::to_string(body.size()) + "\r\n\r\n";
        send(s, head.data(), int(head.size()), 0);
        const size_t end = isPackage && cut ? body.size() / 2 : body.size();
        for (size_t at = 0; at < end; at += 4096) {
            if (send(s, body.data() + at, int(std::min<size_t>(4096, end - at)), 0) <= 0) break;
            if (isPackage && slow) Sleep(DWORD(int(slow)));
        }
        shutdown(s, SD_SEND);
        while (recv(s, b, sizeof b, 0) > 0) {}
        closesocket(s);
    }
};

static bool waitFor(const std::function<bool()>& done, int seconds = 20) {
    for (int k = 0; k < seconds * 50; k++) {
        if (done()) return true;
        Sleep(20);
    }
    return false;
}

static void rules() {
    using namespace update;
    check(*readVersion("1.14.00.6051500") > *readVersion("1.13.09.6051400") && *readVersion("1.14.02.1") > *readVersion("1.14.01.9") && *readVersion("1.10.00.1") > *readVersion("1.9.99.1"),
        "versions compare by number, part by part");
    check(!readVersion("") && !readVersion("1.14.00") && !readVersion("1.14.00.x") && !readVersion("1.14.00.1.2") && !readVersion("1..0.1"), "and what is not one is refused");
    check(shortVersion(*readVersion("1.4.0.77")) == "1.04.00", "the tag of a release");

    check(placeOf("ValEngine/play/extractor/extractor.dll") == "app/extractor/extractor.dll" && placeOf("ValEngine/ValEngine.exe") == "root/ValEngine.exe"
        && placeOf("ValEngine/licenses/a.txt") == "root/licenses/a.txt" && placeOf("ValEngine/play/") == "", "each file goes to its place");
    check(placeOf("ValEngine/local/put the usmap here.txt") == "" && placeOf("ValEngine/drills/a.drill") == "" && placeOf("ValEngine/data/Ascent.map") == "" && placeOf("ValEngine/.env") == "",
        "nothing goes over what is of the person");
    bool refused = true;
    for (const char* bad : {"ValEngine/../evil.exe", "../evil.exe", "/evil.exe", "C:/evil.exe", "ValEngine/play/..\\..\\evil.exe", "ValEngine/play/./a", "ValEngine//a", "ValEngine/play/a:b",
        "ValEngine/play/settings.ini", "ValEngine/play/SETTINGS.INI", "ValEngine/play/next/app/a", "ValEngine/play/nul.txt", "ValEngine/play/com1", "ValEngine/play/a. ", "Other/a", ""})
        if (placeOf(bad)) refused = false, std::printf("  accepted: %s\n", bad);
    check(refused, "paths that leave the folder, or touch the settings, refuse the package");

    const std::string sum(64, 'a');
    const std::string good = "ValEngine-update 1\nversion 1.14.00.6051500\nruntime ab12\nprograms a.update 10 " + sum + "\nwhole a.zip 20 " + sum + "\n";
    check(readOffer(good) && readOffer(good)->whole.size == 20, "the offer is read");
    check(!readOffer("<html>not found</html>") && !readOffer(good.substr(0, good.size() - 9)) && !readOffer(std::string(good).replace(good.find("a.update"), 8, "../../ab")), "and refused when it is not whole");

    const fs::path file = ownTemp("val_update_tests_sum");
    write(file, "abc");
    check(sha256Of(file) == std::string("ba7816bf8f01cfea414140de5dae2223") + "b00361a396177a9cb410ff61f20015ad", "SHA-256");
    fs::remove(file);
}

static void data(const fs::path& folder) {
    const DataVersions v("# nothing\nextractor ab\n*.map 1\nAscent.map 2\n*.weapon 2\nskins/*.weapon 1\nvoices/*.voices 2\n");
    check(v.of("Ascent.map") == 3 && v.of("Sky.map") == 1 && v.of("Ghost.weapon") == 2 && v.of("skins/A.weapon") == 1 && v.of("Ascent.air") == 0, "one file, or all of a kind");
    for (const char* f : {"Ascent.map", "Sky.map", "Ghost.weapon", "Odin.weapon", "skins/A.weapon", "voices/Wushu.voices", "voices/Wushu.enemy.voices"}) write(folder / f, "x");
    check(DataVersions::madeWith(folder / "Ghost.weapon") == 1, "a file with nothing next to it is of version 1");
    write(folder / "Odin.weapon.version", "2");
    check(v.old(folder) == std::vector<std::string>{"Ascent.map", "Ghost.weapon", "voices/Wushu.voices"}, "only what changed is old, and only if it is there");
    write(folder / "Ascent.map.version", "9");
    write(folder / "Ghost.weapon.version", "");
    check(!v.isOld(folder, "Ascent.map") && v.isOld(folder, "Ghost.weapon"), "a newer file is not old, and a broken note counts as none");
    check(DataVersions::current().of("Ghost.weapon") >= 2 && DataVersions::current().of("skins/A.weapon") >= 1 && DataVersions::current().of("Game.hud") >= 1, "the numbers of this version are inside it");
}

// An installed game, with what the person made.
struct Install {
    fs::path root;
    std::map<std::string, std::string> own{{"play/settings.ini", "mine"}, {"data/loadout.txt", "skins"}, {"data/Ascent.map", "map"}, {"drills/a.drill", "drill"}, {"beatmaps/b.beatmap", "song"},
        {".env", "key"}, {"local/valorant.usmap", "mappings"}};
    Install(const fs::path& where, const fs::path& launcher, const fs::path& game) : root(where) {
        fs::remove_all(root);
        for (const auto& [f, text] : own) write(root / f, text);
        write(root / "play/version.txt", "1.13.09.1\n");
        write(root / "play/extractor/runtime.txt", "ab12\n");
        write(root / "play/extractor/extractor.dll", "old");
        fs::copy_file(launcher, root / "ValEngine.exe");
        fs::copy_file(game, root / "play/ValEngine.exe");
    }
    fs::path play() const { return root / "play"; }
    bool keepsOwn() const {
        for (const auto& [f, text] : own)
            if (read(root / f) != text) return false;
        return true;
    }
    bool hasNothing() const { return !fs::exists(play() / "next") && !fs::exists(play() / "update"); }  // neither downloaded nor left halfway
    int launch() const {
        std::wstring command = L"\"" + (root / L"ValEngine.exe").wstring() + L"\" Menu wait";
        STARTUPINFOW si{};
        si.cb = sizeof si;
        PROCESS_INFORMATION pi{};
        if (!CreateProcessW(nullptr, command.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) return -1;
        DWORD code = 99;
        if (WaitForSingleObject(pi.hProcess, 30000) == WAIT_TIMEOUT) TerminateProcess(pi.hProcess, 98);
        GetExitCodeProcess(pi.hProcess, &code);
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
        return int(code);
    }
};

int wmain(int argc, wchar_t** argv) {
    if (argc < 3) return 2;
    const fs::path launcher = argv[1], game = argv[2], folder = fs::temp_directory_path() / (L"val_update_tests_\u00e7_" + std::to_wstring(GetCurrentProcessId()));
    rules();
    data(folder / "data");

    Server server;
    const std::string version = "1.14.00.6051500";
    const auto packed = [&](std::map<std::string, std::string> more = {}) {
        std::map<std::string, std::string> files{{"ValEngine/ValEngine.exe", read(launcher) + "new"}, {"ValEngine/play/ValEngine.exe", read(game) + "new"}, {"ValEngine/play/version.txt", version + "\n"},
            {"ValEngine/play/extractor/extractor.dll", "new"}, {"ValEngine/README.md", "read"}, {"ValEngine/local/note.txt", "no"}};
        files.merge(more);
        return zip(files);
    };
    const auto offer = [&](const std::string& programs, const std::string& whole, const std::string& lie = "", const std::string& runtime = "ab12") {
        const fs::path file = folder / "sum";
        const auto sum = [&](const std::string& s) { write(file, s); return update::sha256Of(file); };
        const std::lock_guard hold(server.lock);
        server.files["/latest/download/update.txt"] = "ValEngine-update 1\nversion " + version + "\nruntime " + runtime + "\nprograms p.update " + std::to_string(programs.size()) + ' ' + (lie.empty() ? sum(programs) : lie)
            + "\nwhole w.zip " + std::to_string(whole.size()) + ' ' + sum(whole) + "\n";
        server.files["/download/v1.14.00/p.update"] = programs;
        server.files["/download/v1.14.00/w.zip"] = whole;
    };
    offer(packed(), packed({{"ValEngine/play/extractor/runtime.txt", "cd34\n"}}));
    Install home(folder / "home", launcher, game);
    const auto fresh = [&] { return std::make_unique<Updater>(home.play(), "1.13.09.1", update::Source{server.url(), true}); };
    const auto at = [](const Updater& u, Updater::Stage s) { return waitFor([&] { return u.view().stage == s; }); };

    // nothing without the click
    auto u = fresh();
    u->check();
    check(at(*u, Updater::Offered) && u->view().version == "1.14.00", "a new version is found");
    Sleep(300);
    check(server.packages == 0 && home.hasNothing(), "without the click, nothing is downloaded");
    check(home.launch() == 0 && read(home.play() / "version.txt") == "1.13.09.1\n" && server.packages == 0, "nor installed when the game opens again");
    check(server.request.find("User-Agent: ValEngine\r\n") != std::string::npos && server.request.find("Cookie") == std::string::npos && server.request.find("Authorization") == std::string::npos, "the request says nothing about who asks");
    {
        Updater same(home.play(), version, {server.url(), true}), later(home.play(), "1.15.00.1", {server.url(), true}), off(home.play(), "1.13.09.1", {"http://127.0.0.1:1", true});
        Updater open(home.play(), "1.13.09.1", {server.url(), false});
        const int before = server.asked;
        for (Updater* x : {&same, &later, &off, &open}) x->check();
        waitFor([&] { return server.asked == before + 2; });
        Sleep(2500);
        check(same.view().stage == Updater::Nothing && later.view().stage == Updater::Nothing, "the same version, or an older one, is not offered");
        check(off.view().stage == Updater::Nothing && off.view().error.empty(), "without internet, nothing is said");
        check(open.view().stage == Updater::Nothing && server.asked == before + 2, "only HTTPS outside the tests");
    }

    // what goes wrong leaves everything as it was, and may be tried again
    const auto fails = [&](const char* what) {
        u = fresh();
        u->check();
        at(*u, Updater::Offered);
        u->start();
        const bool failed = at(*u, Updater::Failed);
        check(failed && !u->view().error.empty() && home.hasNothing() && home.launch() == 0 && read(home.play() / "version.txt") == "1.13.09.1\n" && home.keepsOwn(), what);
    };
    offer(packed(), packed(), std::string(64, 'b'));
    fails("a file with another hash is not used");
    offer(packed({{"ValEngine/../../evil.txt", "evil"}}), packed());
    fails("nor a package with a path that leaves the folder");
    check(!fs::exists(folder / "evil.txt") && !fs::exists(home.root / "evil.txt") && !fs::exists(home.play() / "evil.txt"), "which wrote nothing");
    offer(packed({{"ValEngine/play/settings.ini", "theirs"}}), packed());
    fails("nor one that would replace the settings");
    offer("this is not a package", packed());
    fails("nor one that does not open");
    offer(packed({{"ValEngine/play/big.bin", std::string(400000, 'x')}}), packed());
    server.cut = 1;
    fails("a download cut in the middle is thrown away");
    server.cut = 0;

    server.slow = 20;
    u = fresh();
    u->check();
    at(*u, Updater::Offered);
    u->start();
    check(waitFor([&] { return u->view().done > 50000; }) && u->view().total > 400000, "the download says how far it is");
    u->cancel();
    check(at(*u, Updater::Offered) && home.hasNothing(), "cancelled, nothing of it stays");
    check(home.launch() == 0 && read(home.play() / "version.txt") == "1.13.09.1\n", "nor is installed later");
    server.slow = 0;

    write(home.play() / "next/app/local.txt", "publish");
    u->start();
    check(at(*u, Updater::Failed) && read(home.play() / "next/app/local.txt") == "publish", "a version left by dev.ps1 publish is not replaced");
    fs::remove_all(home.play() / "next");

    // the whole way
    u->start();
    check(at(*u, Updater::Ready) && fs::exists(home.play() / "next/app/extractor/extractor.dll") && !fs::exists(home.play() / "update"), "with the click it is downloaded, checked and left ready");
    check(read(home.play() / "extractor/runtime.txt") == "ab12\n" && !fs::exists(home.play() / "next/app/extractor/runtime.txt"), "without .NET, which is the same");
    check(home.launch() == 0 && read(home.play() / "version.txt") == version + "\n" && read(home.play() / "extractor/extractor.dll") == "new", "the launcher puts it in its place");
    check(read(home.root / "ValEngine.exe").ends_with("new") && read(home.root / "README.md") == "read" && !fs::exists(home.root / "local/note.txt"), "the launcher too");
    check(!update::isOnTrial(home.root) && read(home.play() / "previous/app/version.txt") == "1.13.09.1\n" && !fs::exists(home.play() / "next"), "and the one before is kept");
    check(waitFor([&] { return read(home.play() / "opened.txt") == "1"; }) && home.keepsOwn(), "what is of the person stays as it was");

    // another .NET, and a version that does not open
    Install other(folder / "other", launcher, game);
    offer(packed(), packed({{"ValEngine/play/extractor/runtime.txt", "cd34\n"}, {"ValEngine/play/breaks.txt", "1"}}), "", "cd34");
    Updater w(other.play(), "1.13.09.1", {server.url(), true});
    w.check();
    at(w, Updater::Offered);
    w.start();
    check(at(w, Updater::Ready) && read(other.play() / "next/app/extractor/runtime.txt") == "cd34\n", "with another .NET, the whole package comes");
    check(other.launch() == 0 && read(other.play() / "version.txt") == "1.13.09.1\n" && read(other.play() / "extractor/extractor.dll") == "old" && read(other.play() / "extractor/runtime.txt") == "ab12\n",
        "a version that does not open gives its place back");
    check(read(other.root / "ValEngine.exe") == read(launcher) && read(other.play() / "ValEngine.exe") == read(game), "with its programs");
    check(waitFor([&] { return read(other.play() / "opened.txt") == "1"; }) && read(other.play() / "told.txt") == version && !fs::exists(other.play() / "next") && other.keepsOwn(), "the game opens, and knows what happened");

    // interrupted in the middle
    Install third(folder / "third", launcher, game);
    write(third.play() / "next/app/extractor/extractor.dll", "new");
    write(third.play() / "next/app/version.txt", version + "\n");
    write(third.play() / "previous/installing", "1");
    fs::create_directories(third.play() / "previous/app/extractor");
    fs::rename(third.play() / "extractor/extractor.dll", third.play() / "previous/app/extractor/extractor.dll");
    check(update::install(third.root) && read(third.play() / "extractor/extractor.dll") == "new", "an installation that was interrupted goes on");
    update::goBack(third.root);
    check(read(third.play() / "extractor/extractor.dll") == "old" && read(third.play() / "version.txt") == "1.13.09.1\n", "and still knows the version before");

    // a file that cannot be replaced
    write(third.play() / "next/app/extractor/extractor.dll", "new");
    write(third.play() / "next/app/version.txt", version + "\n");
    const HANDLE held = CreateFileW((third.play() / L"version.txt").c_str(), GENERIC_READ, 0, nullptr, OPEN_EXISTING, 0, nullptr);
    const bool went = update::install(third.root);
    CloseHandle(held);
    check(!went && read(third.play() / "extractor/extractor.dll") == "old" && read(third.play() / "next/app/extractor/extractor.dll") == "new", "if one file cannot go in, none does");
    check(update::install(third.root) && read(third.play() / "extractor/extractor.dll") == "new", "and it goes in the next time");

    // interrupted in the middle, and then with a file that cannot be replaced
    Install fourth(folder / "fourth", launcher, game);
    write(fourth.play() / "next/app/version.txt", version + "\n");
    write(fourth.play() / "previous/installing", "1");
    fs::create_directories(fourth.play() / "previous/app/extractor");
    fs::rename(fourth.play() / "extractor/extractor.dll", fourth.play() / "previous/app/extractor/extractor.dll");
    write(fourth.play() / "extractor/extractor.dll", "new");
    const HANDLE busy = CreateFileW((fourth.play() / L"version.txt").c_str(), GENERIC_READ, 0, nullptr, OPEN_EXISTING, 0, nullptr);
    const bool mixed = update::install(fourth.root);
    CloseHandle(busy);
    check(!mixed && read(fourth.play() / "extractor/extractor.dll") == "old" && read(fourth.play() / "version.txt") == "1.13.09.1\n", "what was put before the interruption goes back too");
    check(update::install(fourth.root) && read(fourth.play() / "extractor/extractor.dll") == "new" && read(fourth.play() / "version.txt") == version + "\n", "   and all of it goes in the next time");
    update::goBack(fourth.root);
    check(read(fourth.play() / "extractor/extractor.dll") == "old" && read(fourth.play() / "version.txt") == "1.13.09.1\n", "   with the whole version before to go back to");

    u.reset();
    for (int k = 0; k < 10; k++) {
        std::error_code e;
        fs::remove_all(folder, e);
        if (!fs::exists(folder, e)) break;
        Sleep(300);
    }
    check(!fs::exists(folder), "nothing is left on the disk");
    std::printf(failures ? "%d failures\n" : "all good\n", failures);
    return failures != 0;
}
