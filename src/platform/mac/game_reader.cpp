// Starts the extractor and watches over it: what src/game/weapons/skins.cpp does with CreateProcess on Windows.
#include "game/weapons/skins.h"
#include <cerrno>
#include <csignal>
#include <fcntl.h>
#include <mach-o/dyld.h>
#include <spawn.h>
#include <sys/resource.h>
#include <sys/wait.h>
#include <unistd.h>
#include <crt_externs.h>

namespace fs = std::filesystem;

GameReader::GameReader(fs::path cache, const wchar_t* log) : cache_(std::move(cache)), log_(cache_ / log) {
    char p[4096];
    uint32_t size = sizeof p;
    if (_NSGetExecutablePath(p, &size)) return;
    std::error_code e;
    for (fs::path d = fs::weakly_canonical(p, e).parent_path(); !d.empty(); d = d.parent_path()) {
        for (const char* r : {"extractor/extractor", "tools/extractor/bin/Release/net10.0/extractor"})
            if (exe_.empty() && fs::is_regular_file(d / r, e)) exe_ = d / r;
        if (!exe_.empty() || d == d.parent_path()) break;
    }
}

GameReader::~GameReader() { stop(); }

// only the extractor this app started
void GameReader::stop() {
    if (!process_) return;
    const pid_t who = pid_t(intptr_t(process_));
    kill(who, SIGTERM);
    for (int tries = 0; waitpid(who, nullptr, WNOHANG) == 0; tries++) {
        if (tries == 40) kill(who, SIGKILL);
        usleep(5000);
    }
    process_ = nullptr;
}

bool GameReader::init(const std::vector<std::string>& args) {
    if (process_ || exe_.empty()) return false;
    std::string exe = exe_.string();
    const std::string log = log_.string();
    std::vector<std::string> words(args);
    std::vector<char*> argv{exe.data()};
    for (std::string& a : words) argv.push_back(a.data());
    argv.push_back(nullptr);
    posix_spawn_file_actions_t files;
    posix_spawn_file_actions_init(&files);
    posix_spawn_file_actions_addopen(&files, 1, log.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0644);
    posix_spawn_file_actions_adddup2(&files, 1, 2);
    posix_spawn_file_actions_addopen(&files, 0, "/dev/null", O_RDONLY, 0);
    posix_spawnattr_t how;
    posix_spawnattr_init(&how);
    posix_spawnattr_setflags(&how, POSIX_SPAWN_CLOEXEC_DEFAULT);
    pid_t who = 0;
    const int bad = posix_spawn(&who, exe.c_str(), &files, &how, argv.data(), *_NSGetEnviron());
    posix_spawnattr_destroy(&how);
    posix_spawn_file_actions_destroy(&files);
    if (bad) return false;
    setpriority(PRIO_PROCESS, id_t(who), 5);  // below the game
    process_ = reinterpret_cast<void*>(intptr_t(who));
    lines_.clear();
    result_ = 0;
    return true;
}

int GameReader::check() {
    if (!process_) return -1;
    readLog();
    int how = 1;
    pid_t ended;
    while ((ended = waitpid(pid_t(intptr_t(process_)), &how, WNOHANG)) < 0 && errno == EINTR) {}
    if (ended == 0) return 0;
    process_ = nullptr;
    readLog();
    return result_ = ended > 0 && WIFEXITED(how) && WEXITSTATUS(how) == 0 ? 1 : 2;
}
