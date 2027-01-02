// The file of the settings, with what older versions wrote in it, and the numbers the video takes from them.
#include "engine/render/picture.h"
#include "engine/render/texture_detail.h"
#include "game/settings/settings.h"
#include <cstdio>
#include <filesystem>
#include <fstream>

static int failures = 0;
static void check(bool ok, const char* what) {
    if (!ok) failures++;
    std::printf("%s %s\n", ok ? "ok  " : "FAIL", what);
}

static bool isStandard(const Settings& s) {
    return s.limitBackground == 0 && s.backgroundFps == 30 && s.windowed == 0 && s.letterbox == 0 && s.bloom == 0 && s.vignette == 0
        && s.sharpening == 0 && s.textureFilter() == 16 && s.samples() == 1 && s.clarity == 0 && s.gamma == 2.2f && s.distortion == 1
        && s.smallerTextures() == 0 && s.monitor == 0 && s.limitBattery == 0;
}

int main() {
    const std::string file = (std::filesystem::temp_directory_path() / "val_settings_tests.ini").string();
    std::error_code e;
    const auto reads = [&](const char* text) {
        std::ofstream(file, std::ios::trunc) << text;
        Settings s;
        loadSettings(s, file);
        return s;
    };

    check(isStandard({}), "the standard is the image of before");
    {
        const Settings s = reads("game_fps=500\nmenu_fps=60\nresolution_width=1920\nresolution_height=1440\ntrue_stretch=1\nrender_scale=100\nvsync=1\n");
        check(s.gameFps == 500 && s.menuFps == 60 && s.resolutionWidth == 1920 && s.resolutionHeight == 1440 && s.trueStretch == 1 && s.vsync == 1,
            "a file of an older version is read");
        check(isStandard(s), "and what it does not have is the standard");
    }
    {
        Settings s;
        s.limitBackground = s.windowed = s.letterbox = s.bloom = s.vignette = s.sharpening = 1;
        s.backgroundFps = 45;
        s.anisotropy = 4;
        Settings r;
        check(saveSettings(s, file) && loadSettings(r, file), "it is saved and read");
        check(r.limitBackground == 1 && r.windowed == 1 && r.letterbox == 1 && r.bloom == 1 && r.vignette == 1 && r.sharpening == 1
            && r.backgroundFps == 45 && r.textureFilter() == 4, "with everything as it was");
    }
    {
        const Settings s = reads("background_fps=1\nanisotropy=99\nvignette=7\nbloom=-3\nsharpening=nan\nmaterial_quality=2\n");
        check(s.backgroundFps == 30 && s.textureFilter() == 16 && s.vignette == 1 && s.bloom == 0 && s.sharpening == 0, "numbers out of range, and names nobody knows");
        check(reads("anisotropy=0\n").textureFilter() == 1 && reads("anisotropy=7\n").textureFilter() == 4 && reads("anisotropy=8\n").textureFilter() == 8,
            "the filter is always one that exists");
    }
    {
        Settings s;
        s.gameFps = 240;
        s.menuFps = 60;
        check(s.frameLimit(false, false) == 240 && s.frameLimit(true, false) == 60, "a limit for the game and one for the menus");
        check(s.frameLimit(true, true) == 60, "behind another window nothing changes, unless it is asked for");
        s.limitBackground = 1;
        check(s.frameLimit(true, true) == 30 && s.frameLimit(false, true) == 30 && s.frameLimit(false, false) == 240, "the limit behind another window");
        s.backgroundFps = 120;
        check(s.frameLimit(true, true) == 60, "it never raises the one of the menus");
        s.menuFps = 0;
        check(s.frameLimit(true, true) == 120 && s.frameLimit(true, false) == 0, "and counts when the other has no limit");
    }
    {
        Settings s;
        s.antialiasing = 4;
        s.clarity = s.limitBattery = 1;
        s.gamma = 2.6f;
        s.distortion = s.textureQuality = 0;
        s.monitor = 2;
        s.batteryFps = 45;
        Settings r;
        check(saveSettings(s, file) && loadSettings(r, file) && r.samples() == 4 && r.clarity == 1 && r.limitBattery == 1 && std::fabs(r.gamma - 2.6f) < 1e-4f
            && r.distortion == 0 && r.smallerTextures() == 2 && r.monitor == 2 && r.batteryFps == 45, "the second part of the video options too");
        const Settings bad = reads("antialiasing=64\nclarity=-1\ngamma=0\ndistortion=9\ntexture_quality=-4\nmonitor=-2\nbattery_fps=2\n");
        check(bad.samples() == 4 && bad.clarity == 0 && bad.gamma == 1.6f && bad.distortion == 1 && bad.smallerTextures() == 2 && bad.monitor == 0
            && bad.batteryFps == 30, "and its numbers out of range");
        check(reads("antialiasing=3\n").samples() == 2 && reads("antialiasing=0\n").samples() == 1, "as many samples as a video card can have");
    }
    {
        Settings s;
        s.gameFps = 240;
        check(s.frameLimit(false, false, true) == 240, "on the battery nothing changes, unless it is asked for");
        s.limitBattery = 1;
        check(s.frameLimit(false, false, true) == 60 && s.frameLimit(false, false, false) == 240, "the limit on the battery");
        s.limitBackground = 1;
        check(s.frameLimit(false, true, true) == 30, "the lowest one counts");
        s.gameFps = 0;
        check(s.frameLimit(false, false, true) == 60, "also when the game has no limit");
    }
    {
        constexpr int kBc7 = 7, kPlain = 87;
        check(TextureDetail::skipped(kBc7, 2048, 2048, 12, 0) == 0, "high: the textures are whole");
        check(TextureDetail::skipped(kBc7, 2048, 2048, 12, 1) == 1 && TextureDetail::skipped(kBc7, 2048, 2048, 12, 2) == 2, "medium and low leave the largest out");
        check(TextureDetail::skipped(kBc7, 512, 512, 10, 2) == 1 && TextureDetail::skipped(kBc7, 256, 256, 9, 2) == 0, "the small ones stay");
        check(TextureDetail::skipped(kBc7, 2048, 2048, 1, 2) == 0 && TextureDetail::skipped(kPlain, 2048, 2048, 12, 2) == 0, "and the ones with one size, or not compressed");
        check(TextureDetail::skipped(kBc7, 1000, 1000, 10, 2) == 1 && TextureDetail::skipped(kBc7, 2048, 4, 12, 2) == 0, "always in whole blocks");
    }
    {
        const auto is = [](const Picture& p, float x, float y, float w, float h) { return p.x == x && p.y == y && p.w == w && p.h == h; };
        check(is(fitPicture(2560, 1440, 1920, 1440, false), 0, 0, 2560, 1440), "stretched to the whole window");
        check(is(fitPicture(2560, 1440, 1920, 1440, true), 320, 0, 1920, 1440), "4:3 between bars at the sides");
        check(is(fitPicture(1920, 1080, 1280, 960, true), 240, 0, 1440, 1080), "as big as it fits");
        check(is(fitPicture(1280, 1024, 1280, 720, true), 0, 152, 1280, 720), "a wide one between bars above and below");
        check(is(fitPicture(2560, 1440, 1280, 720, true), 0, 0, 2560, 1440), "no bars when the shape is the same");
        const Picture odd = fitPicture(1367, 769, 1024, 768, true);
        check(odd.x >= 0 && odd.x + odd.w <= 1367 && odd.y >= 0 && odd.y + odd.h <= 769 && odd.x == std::floor(odd.x) && odd.w == std::floor(odd.w),
            "in whole pixels, inside the window");
    }
    std::filesystem::remove(file, e);
    return failures ? 1 : 0;
}
