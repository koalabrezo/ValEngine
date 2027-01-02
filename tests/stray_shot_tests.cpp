// The mark of a shot fired without stopping.
#include "game/ui/stray_shot.h"
#include "game/settings/settings.h"
#include "game/weapons/recoil.h"
#include <cmath>
#include <cstdio>
#include <fstream>
#include <map>
#include <sstream>

static int failures = 0;

static void verifies(const char* n, bool ok) {
    std::printf("%s %s\n", ok ? "ok   " : "FAIL", n);
    failures += !ok;
}

static bool nearby(float a, float b, float e = 1e-3f) { return std::fabs(a - b) < e; }

static std::map<std::string, WeaponStats> readWeapons() {
    std::map<std::string, Table> t;
    std::ifstream f(STATS_FILE);
    for (std::string l; std::getline(f, l);) {
        std::istringstream s(l);
        std::string a, n;
        s >> a >> n;
        auto& v = t[a][n];
        for (float x; s >> x;) v.push_back(x);
    }
    std::map<std::string, WeaponStats> r;
    for (const auto& [a, x] : t) r[a] = WeaponStats::assemble(x);
    return r;
}

int main() {
    const Vec3 eye{0, 0, 100}, ahead{1, 0, 0}, hit{1000, 30, 100};

    StrayShotMark m;
    m.fired(0, ahead, true);
    m.landed(eye, hit);
    verifies("standing still shows nothing", !m.shown());
    m.fired(StrayShotMark::kLeast, ahead, true);
    m.landed(eye, hit);
    verifies("nor does an error at the threshold", !m.shown());
    m.landed(eye, hit);
    verifies("a bullet with no shot behind it shows nothing", !m.shown());

    m.fired(3, ahead, true);
    verifies("nothing before the bullet lands", !m.shown());
    m.landed(eye, hit, {-1, 0, 0});
    verifies("the wall keeps its normal and the eye at the shot", m.shown() && m.shown()->normal.x == -1 && m.shown()->from.z == eye.z);
    const float far = std::sqrt(1000.f * 1000 + 30 * 30);
    verifies("moving shows where it was aimed and where it landed", m.shown() && nearby(m.shown()->movement, 3)
        && nearby(m.shown()->landed.y, 30) && nearby(m.shown()->aimed.x, far) && nearby(m.shown()->aimed.y, 0)
        && nearby(m.shown()->aimed.z, 100) && nearby(m.shown()->opacity(), 1));

    m.advance(.2f);
    m.fired(5, ahead, false);
    m.landed(eye, {500, 200, 100});
    verifies("the rest of the burst is ignored", m.shown() && nearby(m.shown()->movement, 3) && nearby(m.shown()->age, .2f));
    m.fired(4, ahead, true);
    m.landed(eye, {500, 200, 100});
    verifies("a new one replaces the old", m.shown() && nearby(m.shown()->movement, 4) && nearby(m.shown()->landed.y, 200)
        && nearby(m.shown()->age, 0));

    verifies("a bot has no fixed face", m.shown() && dot(m.shown()->normal, m.shown()->normal) == 0);
    m.fired(4, ahead, false);
    m.missed();
    verifies("a later bullet lost in the air leaves the mark alone", m.shown());
    m.advance(StrayShotMark::kHold);
    verifies("in full while it holds", m.shown() && nearby(m.shown()->opacity(), 1));
    m.advance(StrayShotMark::kFade / 2);
    verifies("half way through the fade", m.shown() && nearby(m.shown()->opacity(), .5f));
    m.advance(StrayShotMark::kFade / 2 + .001f);
    verifies("and it goes, in under a second", !m.shown() && StrayShotMark::kLasts < 1);

    m.fired(3, ahead, true);
    m.landed(eye, hit);
    m.fired(0, ahead, true);
    verifies("a shot fired well takes the old mark away", !m.shown());

    m.fired(3, ahead, true);
    m.missed();
    m.landed(eye, hit);
    verifies("a first bullet lost in the air leaves no impact or pending shot", !m.shown());

    m.fired(NAN, ahead, true);
    m.landed(eye, hit);
    m.fired(INFINITY, ahead, true);
    m.landed(eye, hit);
    m.fired(3, {NAN, 0, 0}, true);
    m.landed(eye, hit);
    m.fired(3, ahead, true);
    m.landed(eye, {INFINITY, 0, 0});
    verifies("non-finite values show nothing", !m.shown());
    m.fired(3, ahead, true);
    m.landed(eye, hit);
    m.advance(NAN);
    m.advance(-1);
    verifies("and do not age the mark", m.shown() && nearby(m.shown()->age, 0));
    m.clear();
    verifies("clear removes it", !m.shown());

    // What the weapon calls the first of a burst: the recoil remembers no bullet before it.
    auto weapons = readWeapons();
    bool counts = !weapons.empty();
    for (const auto& [name, w] : weapons) {
        Recoil r;
        r.use(&w);
        r.reset(1);
        const ShotState still;
        const float interval = 1 / std::max(.05f, w.shot.fireRate);
        auto waits = [&](float s) { for (int i = 0; i < 100; i++) r.step(s / 100, still); };
        counts &= std::lround(r.currentBurst()) == 0;
        r.fire(still);
        waits(interval);
        counts &= std::lround(r.currentBurst()) > 0;
        waits(3);
        counts &= std::lround(r.currentBurst()) == 0;
    }
    verifies("every weapon tells the first bullet from the rest", counts);

    Settings a, b;
    verifies("the setting starts off", a.strayShot == 0);
    a.strayShot = 1;
    a.strayShotColor = 0x01ABCDEF;
    const char* file = "stray_shot_tests.ini";
    verifies("the setting is saved and read", saveSettings(a, file) && loadSettings(b, file) && b.strayShot == 1);
    verifies("all four color bytes survive", b.strayShotColor == a.strayShotColor);
    std::ofstream(file) << "stray_shot_color=fe0123zz\n";
    Settings invalid;
    verifies("invalid color keeps the default", loadSettings(invalid, file) && invalid.strayShotColor == Settings{}.strayShotColor);
    std::remove(file);
    std::printf("%d failure(s)\n", failures);
    return failures != 0;
}
