#include "update/install.h"
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <fstream>
#include <vector>

namespace fs = std::filesystem;

namespace update {

namespace {
    // Moving replaces the name and never writes inside the old file, which may be a hard link to the copy of dev.ps1. Another program, such as
    // an antivirus, may be looking at the file: tries again.
    bool move(const fs::path& from, const fs::path& to) {
        std::error_code e;
        fs::create_directories(to.parent_path(), e);
        for (int tries = 0; !MoveFileExW(from.c_str(), to.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_COPY_ALLOWED | MOVEFILE_WRITE_THROUGH);) {
            if (++tries == 3) return false;
            Sleep(700);
        }
        return true;
    }

    std::vector<fs::path> filesIn(const fs::path& folder) {
        std::vector<fs::path> r;
        std::error_code e;
        for (fs::recursive_directory_iterator i(folder, e), end; !e && i != end; i.increment(e))
            if (!i->is_directory(e)) r.push_back(i->path().lexically_relative(folder));
        return r;
    }

    std::string lineOf(const fs::path& file) {
        std::string l;
        std::getline(std::ifstream(file), l);
        return l;
    }

    struct Folders {
        fs::path play, next, previous;
        explicit Folders(const fs::path& root) : play(root / L"play"), next(play / L"next"), previous(play / L"previous") {}
    };
}

bool install(const fs::path& root) {
    const Folders at(root);
    std::error_code e;
    if (!fs::exists(at.next, e)) return false;
    // without this mark, what is in "previous" is from another update. With it, this one was interrupted: what was kept is still the version before
    const fs::path mark = at.previous / L"installing";
    if (!fs::exists(mark, e)) {
        fs::remove_all(at.previous, e);
        fs::create_directories(at.previous, e);
        std::ofstream(mark) << "1\n";
        if (!fs::exists(mark, e)) return false;
    }
    for (const fs::path& f : filesIn(at.next / L"data"))
        if (!move(at.next / L"data" / f, root / L"data" / f)) return false;

    struct Step { fs::path from, to, kept; };
    std::vector<Step> done;
    for (const auto& [part, to] : {std::pair{L"app", at.play}, std::pair{L"root", root}})  // the launcher, which is open, is in the last one
        for (const fs::path& f : filesIn(at.next / part)) {
            const Step s{at.next / part / f, to / f, at.previous / part / f};
            const bool keeps = fs::exists(s.to, e) && !fs::exists(s.kept, e);
            if ((!keeps || move(s.to, s.kept)) && move(s.from, s.to)) {
                done.push_back(s);
                continue;
            }
            if (fs::exists(s.kept, e) && !fs::exists(s.to, e)) move(s.kept, s.to);
            for (size_t k = done.size(); k--;) {
                // the old one only comes back over a new one that is already safe in "next"
                if (move(done[k].to, done[k].from) && fs::exists(done[k].kept, e)) move(done[k].kept, done[k].to);
            }
            // what an installation interrupted before this one had already put in its place goes back too: otherwise the two versions would stay
            // mixed, and the next one would throw away the old files
            bool whole = true;
            for (const auto& [was, place] : {std::pair{L"app", at.play}, std::pair{L"root", root}})
                for (const fs::path& k : filesIn(at.previous / was)) {
                    const fs::path next = at.next / was / k;
                    if (fs::exists(place / k, e) && !fs::exists(next, e) && !move(place / k, next)) whole = false;
                    else whole &= move(at.previous / was / k, place / k);
                }
            if (whole) fs::remove(mark, e);
            return false;
        }
    std::ofstream(at.previous / L"trial") << lineOf(at.play / L"version.txt") << '\n';
    fs::remove_all(at.next, e);
    fs::remove(mark, e);
    return true;
}

bool isOnTrial(const fs::path& root) {
    std::error_code e;
    return fs::exists(Folders(root).previous / L"trial", e);
}

void goBack(const fs::path& root) {
    const Folders at(root);
    std::error_code e;
    int aside = 0;
    for (const auto& [part, to] : {std::pair{L"app", at.play}, std::pair{L"root", root}})
        for (const fs::path& f : filesIn(at.previous / part)) {
            // a program that is open lets its file have another name, but not be replaced
            if (!MoveFileExW((at.previous / part / f).c_str(), (to / f).c_str(), MOVEFILE_REPLACE_EXISTING)) {
                move(to / f, at.previous / (L"aside" + std::to_wstring(aside++)));
                move(at.previous / part / f, to / f);
            }
        }
    move(at.previous / L"trial", at.previous / L"failed");
}

std::string opened(const fs::path& play) {
    std::error_code e;
    fs::remove(play / L"previous" / L"trial", e);
    const std::string failed = lineOf(play / L"previous" / L"failed");
    fs::remove(play / L"previous" / L"failed", e);
    return failed;
}

}
