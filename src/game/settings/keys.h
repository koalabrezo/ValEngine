// Keys of each action, with two independent slots and optional modifiers.
#pragma once
#include <array>
#include <string>

enum Action {
    ActForward, ActBack, ActLeft, ActRight, ActJump, ActCrouch, ActWalk, ActPrimary, ActSecondary, ActMelee, ActLastWeapon, ActNextWeapon,
        ActPreviousWeapon, ActFire, ActAim, ActReload, ActInspect, ActUse, ActSpike, ActAbilityC, ActAbilityQ, ActAbilityE, ActUltimate, ActShop, ActScoreboard, ActChat, ActRestart, ActMenu, ActRevealBots, ActAgentSelect, ActSwapDuelSpawns, ActDuelCircle, ActDuelAddPoints, ActDuelDeletePoint, kActionCount
};

inline constexpr int kWheelUp = 256, kWheelDown = 257, kNumpadEnter = 258, kKeyCount = 259;
inline constexpr int kBindingSlots = 2, kBindingShift = 9, kBindingMask = 511;
enum KeyModifier { ModCtrl = 1, ModShift = 2, ModAlt = 4, ModWin = 8 };
inline int bindingKey(int binding) { return binding & kBindingMask; }
inline int bindingModifiers(int binding) { return binding >> kBindingShift; }
inline int makeBinding(int key, int mods) { return key | (mods << kBindingShift); }
inline bool validBinding(int binding) { return binding >= 0 && bindingModifiers(binding) <= 15 && bindingKey(binding) < kKeyCount && (binding == 0 || bindingKey(binding) != 0); }
int keyModifier(int key);
int heldModifiers(const std::array<bool, kKeyCount>& pressed);
bool bindingDown(int binding, const std::array<bool, kKeyCount>& pressed);
inline bool isWheel(int key) { return key == kWheelUp || key == kWheelDown; }

// What is in the hand after a turn, 1 to the next one and -1 to the previous: primary (0), secondary (1) and knife (2). An empty slot is
// skipped, and at the ends it stays, unless it wraps around.
inline int slotAfter(int slot, int turn, bool wraps, std::array<bool, 3> has) {
    const int n = int(has.size());
    for (int q = slot + turn, tries = 0; tries < n; q += turn, tries++) {
        if (!wraps && (q < 0 || q >= n)) break;
        if (const int s = (q % n + n) % n; has[size_t(s)]) return s;
    }
    return slot;
}

// key: name in the settings file
struct ActionInfo {
    const char* lookupKey;
    const char* name;
    int standard;
};

extern const std::array<ActionInfo, kActionCount> kActionInfos;

struct Keys {
    std::array<std::array<int, kBindingSlots>, kActionCount> t;
    Keys() { standard(); }
    void standard();
    void bind(int action, int place, int key);  // actions may share a key; each action uses it once
    int first(Action action) const;
};

std::string keyName(int key);

// Toggle or hold: returns whether the action applies now.
struct Toggle {
    bool on = false, before = false;

    bool step(bool pressed, bool toggle) {
        if (toggle) {
            if (pressed && !before) on = !on;
        } else on = pressed;
        before = pressed;
        return on;
    }
};
