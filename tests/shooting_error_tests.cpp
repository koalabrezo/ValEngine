#include "game/settings/settings.h"
#include "game/weapons/recoil.h"
#include "game/weapons/shooting_error.h"
#include "game/weapons/weapon_stats.h"
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <map>
#include <sstream>

namespace {
    int failures = 0;

    void check(bool ok, const char* what) {
        if (!ok) {
            std::printf("FAIL %s\n", what);
            failures++;
        }
    }

    void near(float actual, float expected, float eps, const char* what) {
        if (!std::isfinite(actual) || std::fabs(actual - expected) > eps) {
            std::printf("FAIL %s: got %.4f, expected %.4f\n", what, actual, expected);
            failures++;
        }
    }
}

int main() {
    // 1. Recording, normalization, and time-window expiration
    ShootingErrorLog log;
    log.record(.25f, 0.f, 10.0);
    log.record(.50f, 1.50f, 12.5);
    const auto bars = log.bars(12.5);
    check(bars.size() == 2, "two bars inside the window");
    near(bars[0].x, .5f, 1e-4f, "halfway through the 5s window");
    near(bars[0].firing, .25f / ShootingErrorLog::kMaxDegrees, 1e-4f, "standing firing error fraction");
    near(bars[0].movement, 0.f, 1e-4f, "standing shot has zero movement error");
    near(bars[1].x, 1.f, 1e-4f, "newest shot sits at the right edge");
    near(bars[1].firing, .50f / ShootingErrorLog::kMaxDegrees, 1e-4f, "burst firing error fraction");
    near(bars[1].movement, 1.50f / ShootingErrorLog::kMaxDegrees, 1e-4f, "moving shot shows movement error");

    // 2. Clamping so firing + movement never exceeds 1.0
    log.record(1.5f, 8.0f, 13.0);
    const auto clamped = log.bars(13.0);
    check(clamped.size() == 3, "third shot added");
    near(clamped[2].firing + clamped[2].movement, 1.f, 1e-4f, "stacked bar height clamps to 1.0");
    near(clamped[2].firing, .5f, 1e-4f, "firing base keeps its proportion");

    // 3. Old shots slide out after kWindow seconds
    const auto aged = log.bars(15.1);
    check(aged.size() == 2, "oldest shot expires past kWindow");

    // 4. Buffer cap and clear()
    for (int i = 0; i < 200; i++) log.record(.2f, .1f, 20.0 + i * 0.01);
    check(log.size() <= ShootingErrorLog::kMaxSamples, "ring buffer respects kMaxSamples");
    log.clear();
    check(log.size() == 0 && log.bars(25.0).empty(), "clear empties log");

    // 5. Real weapon recoil separation: standing vs running vs post-jump landing
    std::map<std::string, Table> tables;
    {
        std::ifstream f(STATS_FILE);
        for (std::string l; std::getline(f, l);) {
            std::istringstream ss(l);
            std::string gun, key;
            ss >> gun >> key;
            auto& vals = tables[gun][key];
            for (float x; ss >> x;) vals.push_back(x);
        }
    }
    check(tables.contains("Vandal"), "load Vandal stats");
    const WeaponStats vandal = WeaponStats::assemble(tables["Vandal"]);
    Recoil r;
    r.use(&vandal);
    r.reset(1);

    const ShotState still{.speed = 0, .onGround = true};
    const auto eStill = r.errors(still);
    check(eStill[0] > 0.f && eStill[1] == 0.f, "standing Vandal shot is pure firing error");

    const ShotState running{.speed = 1.f, .onGround = true};
    r.step(.05f, running);
    const auto eRun = r.errors(running);
    check(eRun[1] > 1.f, "running Vandal shot produces large movement error");

    // Jump and immediately land: landing inaccuracy counts as movement error (blue), not firing error
    r.reset(1);
    const ShotState air{.speed = 0, .onGround = false};
    r.step(.1f, air);
    r.step(.01f, still);  // just landed
    const auto eLand = r.errors(still);
    check(eLand[1] > 0.f && eLand[0] <= eStill[0] + 1e-3f, "post-jump landing error counts as movement error");

    // 6. Settings persistence
    const std::filesystem::path ini = L"shooting_error_tests.ini";
    Settings s;
    check(s.shootingError == 0.f, "shooting error graph defaults to off");
    s.shootingError = 1.f;
    check(saveSettings(s, ini), "save settings with shooting_error");
    Settings loaded;
    check(loadSettings(loaded, ini) && loaded.shootingError == 1.f, "load settings preserves shooting_error");
    std::error_code ec;
    std::filesystem::remove(ini, ec);

    std::printf("%d failures\n", failures);
    return failures != 0;
}
