// Tests for WeaponNav: 1P weapon and cosmetic movement/navigation state machine transitions.
#include "game/weapons/weapon_nav.h"
#include <cmath>
#include <iostream>

namespace {
    int failures = 0;
    int checks = 0;

    void check(bool ok, const char* what) {
        checks++;
        if (!ok) {
            std::cerr << "FAIL: " << what << "\n";
            failures++;
        }
    }

    float weightSum(const WeaponNav& nav) {
        float s = 0;
        for (float v : nav.w) s += v;
        return s;
    }
}

int main() {
    constexpr float dt = 1.f / 60.f;
    const WeaponNav::Clips starPower{true, 0.8f, 0.f, 0.f};
    const WeaponNav::Clips dragon{true, 0.8f, 0.567f, 0.567f};
    const WeaponNav::Clips none{};

    // 1. Skins with no movement/navigation clips stay at Idle forever.
    {
        WeaponNav nav;
        for (int i = 0; i < 60; i++) nav.step(dt, i < 10 || i > 45, i >= 50, 0, none);
        check(nav.state() == WeaponNav::Idle, "no-clip skin stays Idle");
        check(std::fabs(nav.w[WeaponNav::Idle] - 1.f) < 1e-5f, "no-clip skin Idle weight stays 1");
    }

    // 2. Evori Dreamwings jump -> air -> land -> settle back to Idle.
    {
        WeaponNav nav;
        nav.step(dt, true, false, 0, starPower);  // prime initial ground state
        check(nav.state() == WeaponNav::Idle, "starts Idle on ground");

        // Jump for 0.675 s (~41 frames)
        for (int i = 0; i < 41; i++) {
            nav.step(dt, false, false, 0, starPower);
            check(std::fabs(weightSum(nav) - 1.f) < 1e-5f, "weights sum to 1 during jump");
        }
        check(nav.state() == WeaponNav::Jump, "in Jump state while airborne");
        check(std::fabs(nav.w[WeaponNav::Jump] - 1.f) < 1e-5f, "Jump reaches full weight after 0.2 s");
        check(nav.t[WeaponNav::Jump] > 0.65f && nav.t[WeaponNav::Jump] < 0.70f, "Jump playback time advances");

        // Land: crossfades directly from Jump to Land over 0.1 s without dipping into Idle
        nav.step(dt, true, false, 0, starPower);
        check(nav.state() == WeaponNav::Land, "enters Land on landing after >0.15 s airtime");
        check(nav.w[WeaponNav::Idle] < 1e-5f, "Jump->Land crossfade has zero Idle dip");
        for (int i = 0; i < 6; i++) nav.step(dt, true, false, 0, starPower);
        check(std::fabs(nav.w[WeaponNav::Land] - 1.f) < 1e-5f, "Land reaches full weight after 0.1 s");

        // Stays in Land until near end of 0.8 s clip when standing still
        for (int i = 0; i < 35; i++) nav.step(dt, true, false, 0, starPower);
        check(nav.state() == WeaponNav::Land, "still in Land mid-clip while standing");

        // Finishes 0.8 s Land clip -> transitions to Idle over 0.5 s
        for (int i = 0; i < 15; i++) nav.step(dt, true, false, 0, starPower);
        check(nav.state() == WeaponNav::Idle, "returns to Idle when Land finishes");
        for (int i = 0; i < 32; i++) nav.step(dt, true, false, 0, starPower);
        check(std::fabs(nav.w[WeaponNav::Idle] - 1.f) < 1e-5f, "Idle weight reaches 1 after 0.5 s crossfade");
    }

    // 3. Running fast exits Land early (remaining < 0.4 s when speed > 150 cm/s).
    {
        WeaponNav nav;
        nav.step(dt, true, false, 0, starPower);
        for (int i = 0; i < 40; i++) nav.step(dt, false, false, 300.f, starPower);
        for (int i = 0; i < 26; i++) nav.step(dt, true, false, 300.f, starPower);  // ~0.43 s > 0.4 s
        check(nav.state() == WeaponNav::Idle, "fast movement exits Land early at remaining < 0.4 s");
    }

    // 4. Tiny drop <= 0.15 s returns to Idle instead of triggering JumpLand.
    {
        WeaponNav nav;
        nav.step(dt, true, false, 0, starPower);
        for (int i = 0; i < 5; i++) nav.step(dt, false, false, 0, starPower);  // 0.083 s
        nav.step(dt, true, false, 0, starPower);
        check(nav.state() == WeaponNav::Idle, "short drop skips JumpLand");
    }

    // 5. Bunny-hop mid-landing interrupts continuously with zero weight discontinuity.
    {
        WeaponNav nav;
        nav.step(dt, true, false, 0, starPower);
        for (int i = 0; i < 40; i++) nav.step(dt, false, false, 0, starPower);
        for (int i = 0; i < 10; i++) nav.step(dt, true, false, 0, starPower);
        check(nav.state() == WeaponNav::Land, "in Land before bunny-hop");
        const float landBefore = nav.w[WeaponNav::Land];
        nav.step(dt, false, false, 0, starPower);
        check(nav.state() == WeaponNav::Jump, "bunny-hop immediately enters Jump");
        check(std::fabs(weightSum(nav) - 1.f) < 1e-5f, "bunny-hop weights sum to 1");
        check(nav.w[WeaponNav::Land] > landBefore * 0.9f, "bunny-hop blends smoothly from Land without snapping");
    }

    // 6. CrouchIn -> Idle -> CrouchOut -> Jump interrupt (Dragon / Golem / Macaron).
    {
        WeaponNav nav;
        nav.step(dt, true, false, 0, dragon);
        nav.step(dt, true, true, 0, dragon);
        check(nav.state() == WeaponNav::CrouchIn, "crouching enters CrouchIn");
        for (int i = 0; i < 34; i++) nav.step(dt, true, true, 0, dragon);  // ~0.567 s
        check(nav.state() == WeaponNav::Idle, "CrouchIn finishes back to Idle");
        check(nav.crouchBlend > 0.99f, "crouchBlend reaches 1 while crouched");

        nav.step(dt, true, false, 0, dragon);
        check(nav.state() == WeaponNav::CrouchOut, "standing up enters CrouchOut");
        nav.step(dt, false, false, 0, dragon);
        check(nav.state() == WeaponNav::Jump, "jumping during CrouchOut enters Jump");
        check(std::fabs(weightSum(nav) - 1.f) < 1e-5f, "CrouchOut->Jump weights sum to 1");
    }

    // 7. Reset clears active jump state cleanly.
    {
        WeaponNav nav;
        nav.step(dt, true, false, 0, starPower);
        for (int i = 0; i < 20; i++) nav.step(dt, false, false, 0, starPower);
        nav.reset();
        check(nav.state() == WeaponNav::Idle, "reset returns state to Idle");
        check(std::fabs(nav.w[WeaponNav::Idle] - 1.f) < 1e-5f, "reset restores Idle weight 1");
    }

    std::cout << checks << " checks, " << failures << " failures\n";
    return failures ? 1 : 0;
}
