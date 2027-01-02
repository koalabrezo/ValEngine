#include "game/drills/prefire_route.h"
#include <cmath>
#include <cstdio>
#include <string>

static int failures = 0;
static void verifies(const char* name, bool ok) {
    std::printf("%s %s\n", ok ? "ok   " : "FAIL", name);
    failures += !ok;
}

static PrefireRoute sample() {
    PrefireRoute r;
    r.title = "Ascent A Main";
    r.drill.map = "Ascent";
    r.drill.start = {0, 0, 0};
    r.drill.spots.resize(3);
    r.order = {2, 0, 1};
    return r;
}

int main() {
    PrefireRoute route = sample();
    verifies("valid ordered route", route.valid());
    PrefireRun run(route);
    verifies("starts at first authored target", run.currentSpot() == 2);
    run.tick(1.25f);
    run.recordShot(false);
    run.recordShot(true);
    verifies("clear advances to next authored target", run.clearCurrent() && run.currentSpot() == 0);
    verifies("records per-target time", run.targetTimes().size() == 1 && std::fabs(run.targetTimes()[0] - 1.25f) < .001f);
    run.tick(.75f);
    run.recordShot(true);
    verifies("accuracy is based on all shots", run.shots() == 3 && run.hits() == 2 && std::fabs(run.accuracy() - 66.6667f) < .01f);
    verifies("second clear preserves order", run.clearCurrent() && run.currentSpot() == 1);
    run.tick(2);
    verifies("last clear completes route", !run.clearCurrent() && run.end() == PrefireRun::End::Completed);
    verifies("completion stores all target times", run.targetTimes().size() == 3);
    run.tick(5);
    verifies("finished run no longer changes", std::fabs(run.elapsed() - 4.f) < .001f);
    run.restart();
    verifies("restart resets progression and stats", run.end() == PrefireRun::End::Running && run.currentSpot() == 2 && run.shots() == 0 && run.targetTimes().empty());
    run.die();
    verifies("death ends run", run.end() == PrefireRun::End::Died);
    run.restart();
    run.abandon();
    verifies("abandon ends run", run.end() == PrefireRun::End::Abandoned);

    PrefireRoute duplicate = sample();
    duplicate.order = {0, 0};
    verifies("duplicate target rejected", !duplicate.valid());
    PrefireRoute missing = sample();
    missing.order = {9};
    verifies("out-of-range target rejected", !missing.valid());
    PrefireRoute empty = sample();
    empty.order.clear();
    verifies("empty route rejected", !empty.valid());
    PrefireRoute noMap = sample();
    noMap.drill.map.clear();
    verifies("route without map rejected", !noMap.valid());
    return failures ? 1 : 0;
}
