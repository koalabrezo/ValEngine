#include "game/modes/duel_report.h"
#include <cstdio>
static int failures = 0;

static void verifies(const char* name, float v, float lo, float hi) {
    const bool ok = v >= lo && v <= hi;
    std::printf("%s %-58s %.3f (expected %.3f to %.3f)\n", ok ? "ok   " : "FAIL", name, v, lo, hi);
    failures += !ok;
}

int main() {
    DuelReport r;
    verifies("nothing yet", float(r.places(DuelReport::TheirPlace).size() + r.killers().size()), 0, 0);
    // three times from the same corner, a step apart; once from a box; once from the floor under it
    r.add({true, {1000, 0, 0}, {0, 0, 0}, "Jett", "Wushu", "Vandal", true, false});
    r.add({true, {1100, 50, 0}, {0, 0, 0}, "Sova", "Hunter", "Vandal", false, false});
    r.add({true, {1050, -50, 0}, {0, 900, 0}, "Jett", "Wushu", "Operator", false, true});
    r.add({true, {3000, 0, 300}, {0, 0, 0}, "Jett", "Wushu", "Vandal", false, false});
    r.add({true, {3000, 0, 0}, {0, 0, 0}, "Sage", "Thorne", "Ghost", true, false});
    r.add({false, {1060, 20, 0}, {100, 0, 0}, "", "", "", true, false});
    r.add({false, {3000, 0, 0}, {5000, 0, 0}, "", "", "", false, false});
    r.add({false, {-4000, 0, 0}, {0, 0, 0}, "", "", "", false, false});
    verifies("deaths", float(r.lost()), 5, 5);
    verifies("kills", float(r.won()), 3, 3);
    const auto theirs = r.places(DuelReport::TheirPlace);
    verifies("places that killed the player, by floor", float(theirs.size()), 3, 3);
    verifies("   the worst one first", float(theirs[0].lost), 3, 3);
    verifies("   in the middle of its deaths", theirs[0].at.x, 1049, 1051);
    verifies("   with the duels won there", float(theirs[0].won), 1, 1);
    verifies("   and how many of them are lost", float(theirs[0].lostShare()), 75, 75);
    verifies("   its weapon", float(theirs[0].gun == "Vandal"), 1, 1);
    verifies("   headshots and through walls", float(theirs[0].head * 10 + theirs[0].wall), 11, 11);
    verifies("   then the one never won against", float(theirs[1].won == 0 && theirs[1].at.z > 200), 1, 1);
    const auto mine = r.places(DuelReport::MyPlace);
    verifies("where the player died", float(mine.size()), 2, 2);
    verifies("   most of them in the same place", float(mine[0].lost), 4, 4);
    const auto killers = r.killers();
    verifies("who killed the player", float(killers.size()), 3, 3);
    verifies("   the one that did it most", float(killers[0].name == "Jett" && killers[0].kills == 3 && killers[0].gun == "Vandal"), 1, 1);
    r.clear();
    verifies("a new match starts empty", float(r.lost() + r.won()), 0, 0);
    std::printf(failures ? "%d failures\n" : "all good\n", failures);
    return failures != 0;
}
