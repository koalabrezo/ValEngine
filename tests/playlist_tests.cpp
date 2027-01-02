#include "game/drills/playlist.h"
#include "own_temp.h"
#include <cstdio>
#include <filesystem>
#include <string>

namespace fs = std::filesystem;

namespace {
    int failures = 0;

    void check(bool ok, const std::string& label) {
        std::printf("%s %s\n", ok ? "ok  " : "FAIL", label.c_str());
        if (!ok) failures++;
    }
}

int main() {
    check(isSafeFilename("ascent_a.drill"), "isSafeFilename accepts normal filename");
    check(!isSafeFilename("../evil.drill"), "isSafeFilename rejects parent traversal");
    check(!isSafeFilename("dir/file.drill"), "isSafeFilename rejects slash");
    check(!isSafeFilename("dir\\file.drill"), "isSafeFilename rejects backslash");
    check(!isSafeFilename(""), "isSafeFilename rejects empty");
    check(formatPlaylistTime(0).empty() && formatPlaylistTime(60) == "1:00" && formatPlaylistTime(95) == "1:35", "formatPlaylistTime formats mm:ss");

    {
        Playlist p;
        p.title = "  ";
        p.steps = {
            {"Ascent", "pre_aim.drill", false, 60},
            {"../bad", "pre_aim.drill", false, 60},
            {"Triad", "../escape.drill", false, 60},
            {"Jam", "", true, 9999},
            {"Duality", "", false, 30},  // missing drill file for non-DM step
        };
        check(p.settle(), "settle succeeds");
        check(p.title == "Playlist", "empty title falls back to Playlist");
        check(p.steps.size() == 2, "invalid and path-traversal steps dropped");
        check(p.steps[0].map == "Ascent" && p.steps[0].drill == "pre_aim.drill" && p.steps[0].seconds == 60, "valid drill step kept");
        check(p.steps[1].map == "Jam" && p.steps[1].deathmatch && p.steps[1].seconds == Playlist::kMaxSeconds, "deathmatch step kept and seconds clamped");
    }

    const fs::path dir = ownTemp("valengine_playlists_test");
    {
        Playlist p;
        p.title = "Daily Aim Warmup";
        p.steps = {
            {"Ascent", "a_main.drill", false, 60},
            {"Triad", "haven_mid.drill", false, 90},
            {"Jam", "", true, 120},
        };
        const fs::path file = newPlaylistFile(dir, p.title);
        check(file.filename() == L"daily-aim-warmup.playlist", "newPlaylistFile creates clean slug");
        check(savePlaylist(p, file), "savePlaylist writes file");
        check(newPlaylistFile(dir, p.title).filename() == L"daily-aim-warmup-2.playlist", "newPlaylistFile avoids collisions");

        Playlist loaded;
        check(loadPlaylist(loaded, file), "loadPlaylist reads saved file");
        check(loaded.title == p.title && loaded.steps.size() == 3, "roundtrip preserves title and step count");
        check(loaded.steps[0].map == "Ascent" && loaded.steps[0].drill == "a_main.drill" && !loaded.steps[0].deathmatch && loaded.steps[0].seconds == 60, "step 0 preserved");
        check(loaded.steps[2].map == "Jam" && loaded.steps[2].deathmatch && loaded.steps[2].seconds == 120, "deathmatch step preserved");

        const auto list = savedPlaylists(dir);
        check(list.size() == 1 && list[0].title == "Daily Aim Warmup" && list[0].steps == 3, "savedPlaylists discovers playlist");

        PlaylistRun run;
        check(!run.active(), "PlaylistRun starts inactive");
        run.start(file, loaded, 0);
        check(run.active() && !run.hasPrev() && run.hasNext() && run.current()->map == "Ascent", "PlaylistRun starts at step 0");
        check(run.advance() && run.index == 1 && run.hasPrev() && run.hasNext() && run.current()->map == "Triad", "advance moves to step 1");
        check(run.advance() && run.index == 2 && !run.hasNext() && run.current()->deathmatch, "advance reaches last step");
        check(!run.advance(), "advance returns false at end");
        check(run.back() && run.index == 1, "back steps backward");
        check(run.jump(0) && run.index == 0, "jump moves directly to step 0");
        check(!run.jump(99), "jump rejects out-of-range index");
        run.stop();
        check(!run.active(), "stop clears active run");
    }

    std::error_code e;
    fs::remove_all(dir, e);
    std::printf(failures ? "%d failed\n" : "all passed\n", failures);
    return failures != 0;
}
