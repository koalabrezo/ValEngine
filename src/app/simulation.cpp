// Keys, player movement and weapon, once per frame.
#include "app/app.h"
#include "game/ui/language.h"
#include <algorithm>
#include <cmath>
#include <utility>

namespace {
    constexpr float kRad = .0174532925f;
}

void App::holdCursor() {
    if (!playing() || ui.shopOpen || (test.on && !pollsMouse())) cursor.release(window);
    else if (!test.pollsAsBefore) cursor.hold(window);
    else {
        RECT r;
        GetClientRect(window, &r);
        MapWindowPoints(window, nullptr, reinterpret_cast<POINT*>(&r), 2);
        ClipCursor(&r);
    }
}

// Each question goes to Windows, so only what some action uses is asked, unless any key may be the one: a mod may ask for all of them.
void App::lookAtKeys() {
    pressed = {};
    if ((test.on && !pollsMouse()) || !ui.focused) return;
    const auto look = [&](int q) { pressed[size_t(q)] = (GetAsyncKeyState(q) & 0x8000) != 0; };
    if (editor || ui.captureAction >= 0 || !mods.live.empty() || test.pollsAsBefore) {
        for (int q = 1; q < 255; q++) look(q);
        return;
    }
    for (const auto& keys : settings.keys.t)
        for (const int q : keys)
            if (q > 0 && q < 255) look(q);
    for (const int q : {VK_F6, VK_LBUTTON, VK_RBUTTON}) look(q);  // drillKeys, and the rest after choosing a key
}

void App::readKeys() {
    holdCursor();
    mouseX = std::exchange(ui.mouse.x, 0);
    mouseY = std::exchange(ui.mouse.y, 0);
    if (test.on && !pollsMouse()) mouseX = mouseY = 0;
    if (elapsed() > 2) {
        if (test.mouse) mouseX = std::exchange(test.mouse, 0);
        if (test.mouseDown) mouseY = std::exchange(test.mouseDown, 0);
    }
    const bool typing = ui.shopOpen && ImGui::GetIO().WantTextInput;
    const bool isOpen = ui.shopOpen || ui.menuOpen;
    if (isOpen && !windowWasOpen) {
        ImGui::GetIO().ClearInputKeys();
        ImGui::GetIO().ClearInputMouse();
    }
    windowWasOpen = isOpen;
    lookAtKeys();
    for (int q = 0; q < 2; q++) {
        const long turns = std::exchange(ui.wheel[q], 0);
        // with the chat open the wheel is only its own
        const bool scrolls = chatOpen && chatShows() && !ui.shopOpen;
        if (scrolls && turns) gameHud.scrollChat(float(q ? -turns : turns));
        pressed[size_t(kWheelUp + q)] = turns > 0 && !scrolls && !test.on;
    }
    for (const FakeKey& q : test.keys)
        if (elapsed() >= q.from && elapsed() < q.until) pressed[size_t(q.k)] = true;
    valid = held = clicked = {};
    for (size_t q = 0; q < kActionCount; q++) {
        bool turned = false;
        for (int tc : settings.keys.t[q])
            if (tc && pressed[size_t(tc)]) (isWheel(tc) ? turned : held[q]) = true;
        valid[q] = held[q] || turned;
        // with the buy menu open the player still walks, as in the game; the mouse and the other keys are of the menu
        const bool moves = q <= ActWalk || q == ActShop;
        if (typing || ui.menuOpen || (ui.shopOpen && !moves)) valid[q] = held[q] = false;
        clicked[q] = valid[q] && (turned || !wasValid[q]);
    }
    wasValid = valid;
    if (clicked[ActChat] && chatShows()) chatOpen = !chatOpen;
    modKeys();
    if (pressed[VK_LBUTTON] || pressed[VK_RBUTTON]) ui.captureRest = ui.captureRest ? 3 : 0;
    else if (ui.captureRest) ui.captureRest--;
    if (ui.captureAction >= 0) captureKey();
    if (!ui.menuOpen && hasWeapons && clicked[ActShop]) ui.shopOpen = !ui.shopOpen && !editor && mayBuy();
}

// Choosing a key in the menu: waits for everything to be released and takes the first.
void App::captureKey() {
    int which = 0;
    for (int q = 1; q < kKeyCount; q++)
        if (pressed[size_t(q)] && q != VK_SHIFT && q != VK_CONTROL && q != VK_MENU && q != VK_ESCAPE && !which)
            which = q;
    if (!ui.menuOpen) ui.captureAction = -1;
    else if (!ui.captureReleased) ui.captureReleased = !which;
    else if (which) {
        if (ui.captureAction == kOsuKeysAction) {
            if (ui.captureSlot == 0) settings.musicOsuKey1 = float(which);
            else settings.musicOsuKey2 = float(which);
        } else if (ui.captureAction < kActionCount) settings.keys.bind(ui.captureAction, ui.captureSlot, which);
        else if (const ModFile* f = modFile(mods.open))  // of a mod
            if (const ModOption* o = f->option(mods.keyOf)) setMod(*f, *o, float(which));
        ui.captureAction = -1;
        ui.captureRest = 3;
    }
}

Command App::handsCommand() {
    Command c;
    const float g = ui.shopOpen ? 0.f : degreesPerCount(settings.sens, 1 + ((weapon.hasScope() ? settings.scopeSens : settings.adsSens) - 1)
        * weapon.aiming(), weapon.zoom()) * .0174532925f;
    yaw = std::remainder(yaw + mouseX * g, 6.28318531f);
    pitch = std::clamp(pitch - mouseY * g, -1.553f, 1.553f);
    c.forward = float(valid[ActForward]) - float(valid[ActBack]);
    c.side = float(valid[ActRight]) - float(valid[ActLeft]);
    if (!alive) c.forward = c.side = 0;
    slowly = c.walk = walks.step(valid[ActWalk], settings.toggleWalk > 0);
    c.crouch = crouches.step(valid[ActCrouch], settings.toggleCrouch > 0);
    if (clicked[ActJump] && alive) jumpRequested = true;
    if (hasWeapons && !request.reading && alive && defuse.since < 0 && !(usesAbilities() && abilities->blocksWeapons())) {
        const int turn = int(clicked[ActNextWeapon]) - int(clicked[ActPreviousWeapon]), wanted = turn
            ? slotAfter(hand, turn, settings.cycleWraps > 0, {!loadout[0].empty(), !loadout[1].empty(), true}) : -1;
        for (int q = 0; q < 2; q++)
            if ((clicked[size_t(ActPrimary + q)] || wanted == q) && hand != q) {
                use(loadout[size_t(q)], skinInUse[loadout[size_t(q)]]);
                break;
            }
        if (clicked[ActMelee] || wanted == 2) hand = 2;
        else if (clicked[ActLastWeapon]) {
            // with an ability in the hands, the last weapon is the one that was there before it
            const int last = usesAbilities() && abilityTook ? abilityHand : lastHand;
            if (last == 2) hand = 2;
            else if (last != hand && !loadout[size_t(last)].empty()) use(loadout[size_t(last)], skinInUse[loadout[size_t(last)]]);
        }
    }
    return c;
}

// Without hands, a test walks forward or follows VAL_MOVE.
Command App::testCommand() {
    Command c;
    c.forward = test.action.empty() ? 1.f : 0.f;
    const auto& [side, height, forward, sideways, lasts] = test.move;
    if (elapsed() > 2 && (lasts <= 0 || elapsed() < 2 + lasts)) {
        yaw += side * kRad * dt;
        pitch = std::clamp(pitch + height * kRad * dt, -1.5f, 1.5f);
        if (forward || sideways) {
            c.forward = forward;
            c.side = sideways;
        }
    }
    return c;
}

void App::simulate() {
    Command c = hands ? handsCommand() : testCommand();
    bots.rules = modded(mode->botRules(settings, alive));
    osuAutoAction = {};
    if (test.on) rhythm ? testRhythm() : testHunt();
    if (rhythm && !test.on && !ui.menuOpen && !ui.shopOpen && int(settings.musicOsuAuto) > 0) {
        osuAutoAction = rhythm->autoPlayStep(int(settings.musicOsuAuto));
        if (osuAutoAction.aim) {
            const Vec3 d = osuAutoAction.target - (player.pos + Vec3{0, 0, player.eye});
            const float len = std::sqrt(dot(d, d));
            if (len > 1e-4f) {
                yaw = std::atan2(d.y, d.x);
                pitch = std::asin(std::clamp(d.z / len, -1.f, 1.f));
            }
        }
    }
    c.yaw = yaw;
    c.pitch = pitch;
    if (drill) c = drill->steer(c);
    stepTime += dt;
    abilityKeys();
    ropeKey();
    MovementSettings mov = settings.mov;
    // faster, it also needs the push to get there and the brakes to stop
    if (const float fast = mods.rules[RuleSpeed]; fast > 1) mov.acceleration *= fast, mov.braking *= fast, mov.minFriction *= fast;
    mov.acceleration *= mods.rules[RuleAcceleration];
    for (float* f : {&mov.friction, &mov.minFriction, &mov.braking}) *f *= mods.rules[RuleFriction];
    mov.airFactor *= mods.rules[RuleAirControl];
    mov.airLimit *= mods.rules[RuleAirControl];
    // higher, with the same gravity
    mov.jumpHeight *= mods.rules[RuleJump];
    mov.jumpTime *= std::sqrt(mods.rules[RuleJump]);
    mov.crouchedHeight *= mods.rules[RuleCrouchHeight];
    mov.crouchFactor *= mods.rules[RuleCrouchSpeed];
    bots.overlooks = mods.rules[RuleOverlooked] > 0;
    if (abilityInHand()) mov.weaponFactor = abilities->weaponFactor();
    else if (hand == 2) mov.weaponFactor = knife.ready() ? knife.speed() : 1;
    else if (weapon.ready())
        mov.weaponFactor = weapon.speed();
    const double before = now();
    const World& world = level.world();
    int steps = 0;
    for (; stepTime >= kStep; stepTime -= kStep, steps++) {
        previousPlayer = player;
        c.jump = std::exchange(jumpRequested, false);
        const auto others = botsActive() ? bots.bodies() : std::vector<OtherBody>{};
        modNow("on_step", kStep);
        if (ownMovement()) {
            stepAbilities(c);
            if (drill) drill->confine(player);
            if (player.onGround) mods.floor = player.pos.z;
            if (botsActive()) bots.step(world, player, settings.mov);
            else bots.stepFallen(world, player, kStep);
            continue;
        }
        mods.floor = -1e9f;
        holdDefuse(c);
        if (portals.holds()) {
            // Buff_TeleportSickness
            c.forward = c.side = 0;
            c.jump = false;
        }
        Command pushed = c;
        pushAbilities(pushed, kStep);
        stepMovement(player, pushed, mov, world, kStep, &others);
        stepAbilities(pushed);
        if (drill) drill->confine(player);
        playSteps(c, mov);
        stepPortals();
        if (botsActive()) bots.step(world, player, settings.mov);
        else bots.stepFallen(world, player, kStep);
    }
    feelExplosion();
    leaveFallZones();
    stepParts();
    lightPortals();
    showCrossings();
    lookAhead(c, mov);
    stepRopes();
    if (steps) measures.stepMs = (now() - before) * 1000 / steps;
    measures.peakSpeed = std::max(measures.peakSpeed, horizontalSpeed(player));
}

// The camera does not wait for the next step: it follows the player moved by the time that is still to simulate.
void App::lookAhead(Command c, const MovementSettings& mov) {
    shown = player;
    if (ownMovement()) {
        shown.pos = previousPlayer.pos + (player.pos - previousPlayer.pos) * float(stepTime / kStep);
        return;
    }
    if (stepTime <= 0) return;
    c.jump = jumpRequested;
    if (defuse.since >= 0 && defuse.leaves < 0) {
        c.forward = c.side = 0;
        c.jump = false;
        c.crouch = true;
    }
    const auto others = botsActive() ? bots.bodies() : std::vector<OtherBody>{};
    pushAbilities(c, float(stepTime));
    stepMovement(shown, c, mov, level.world(), float(stepTime), &others);
}

// otherwise: when there is no ground below
int App::surfaceUnder(const Vec3& feet, int otherwise) const {
    // UFootstepsComponent::PlayFootstepSound: a line from above the feet, at the triangles of what stops a character
    constexpr float kAbove = 20, kBelow = 120;
    constexpr int kSnow = 10;  // DefaultPhysMaterialName: the invisible floors of Icebox. Where a floor with a type is seen, that one: our choice.
    if (level.hasMap && !level.isBackdrop && level.map.steps.any()) {
        const Vec3 top = feet + Vec3{0, 0, kAbove}, bottom = feet - Vec3{0, 0, kBelow};
        const RayHit step = level.map.steps.stepUnder(top, bottom, World::kUntyped), part = level.world().raycast(top, bottom, true);
        if (part.found && part.part >= 0 && (!step.found || part.t < step.t)) return part.surface;
        if (!step.found) return otherwise;
        if (step.surface != World::kUntyped) return step.surface;
        const int seen = level.world().raycast(top, bottom).surface;
        return seen ? seen : kSnow;
    }
    constexpr int kFlesh = 9;  // EAresSurfaceType: the food of the market, which has no step
    // what is drawn under the feet; where there is only an invisible floor, or food lying on it, that one
    const Vec3 from = feet + Vec3{0, 0, 20}, until = feet - Vec3{0, 0, 60};
    RayHit ground = level.world().raycast(from, until);
    if (!ground.found || ground.surface == kFlesh) ground = level.world().raycast(from, until, true);
    return ground.found ? ground.surface : otherwise;
}

void App::playSteps(const Command& c, const MovementSettings& mov) {
    const Foot foot = footsteps.step(previousPlayer, player, c, mov, kStep);
    if (foot == Foot::None || !alive) return;
    groundSurface = surfaceUnder(player.pos, groundSurface);
    if (hasSound) surfaceSounds.step(sound, foot, groundSurface, hand == 2 ? kKnife : weapon.name());
}

// A fall zone of the map kills (BP_PlayerKillVolume). Below all of them, out of the map: back to the spawn.
void App::leaveFallZones() {
    const Vec3& p = player.pos;
    bool fell = false;
    float bottom = level.start.pos.z - 2500;
    for (const FallZone& q : level.map.fallZones) {
        bottom = std::min(bottom, q.minZ);
        // their boxes are bigger than they are. Who is moved by a mod gets anywhere, and only falls by really going down into one
        fell |= q.touches(p, player.height) && !(ownMovement() && p.z > mods.floor - 200);
    }
    if (life <= 0 || (!fell && p.z >= bottom)) return;
    endFall();
    if (!fell) {
        backToStart();
        return;
    }
    dieOfMap("Fall");
}

// Of what the map does, and nobody else.
void App::dieOfMap(const std::string& by) {
    life = 0;
    if (player.rope) letGo(player);
    die(Body, {std::cos(yaw), std::sin(yaw), 0});
    if (narrates()) narrator.say(sound, narration.died());
    chat.say(ChatLog::Channel::Match, by == "Fall" ? tr("Killed by the fall") : tr("Killed by the door"), time);
    gameHud.killed({fighter(-1), fighter(-1), "Fall"}, time);
}

void App::placeCamera() {
    if (editor) {
        drawAlpha = float(stepTime / kStep);
        camera = {editor->eye, yaw, pitch};
        return;
    }
    if (level.isMenu) {
        // drifts over the sky
        camera = {{0, 0, 160}, .12f * std::sin(float(time - startTime) * .05f), .04f, 80};
        return;
    }
    drawAlpha = float(stepTime / kStep);
    const Deviation recoil = weapon.ready() && !weapon.noRecoil ? weapon.camera() : Deviation{};
    camera.eye = shown.pos + Vec3{0, 0, shown.eye + shown.smooth};
    camera.yaw = yaw + recoil.lateral * .0174532925f;
    camera.tilt = std::min(pitch + recoil.vertical * .0174532925f, 1.553f);
    camera.fovH = zoomedFov();
    if (bots.fallen) leaveBody();
    modCamera();
}

float App::zoomedFov() const { return 2 * std::atan(std::tan(103 * .00872664626f) / weapon.zoom()) * 57.2957795f * mods.rules[RuleFov]; }

namespace {
    // The path of the camera is the one of the game (DeathCameraSettings), in less time than the 1 s it takes and the 2.5 s until black. How far it goes comes from the only death of the game that
    // says it (Phoenix's); how much it looks down is ours.
    constexpr float kArmFrom = 50, kArmTo = 325, kArmTime = .7f, kDarkFrom = .7f, kDarkTime = .5f;
    constexpr float kLooksDown = 28 * .0174532925f, kOver = 35;
}

// The camera leaves the eyes and backs away from the body while it falls, on the arm of the game; the mouse still turns it.
void App::leaveBody() {
    const float t = std::min((bots.fallen->tDeath + float(stepTime)) / kArmTime, 1.f), r = 1 - t;
    const float k = 3 * r * r * t * (3.0315f / 3) + 3 * r * t * t * (1 + .0396f / 3) + t * t * t;  // LerpToTargetCurve
    camera.fovH = 103;
    camera.yaw = yaw;
    camera.tilt = std::clamp(pitch - kLooksDown * k, -1.4f, .5f);
    Vec3 target = camera.eye * (1 - k) + (bots.waist(*bots.fallen, drawAlpha) + Vec3{0, 0, kOver}) * k;
    if (const RayHit c = level.world().raycast(camera.eye, target); c.found) target = camera.eye + (target - camera.eye) * (c.t * .9f);
    const Vec3 back{-std::cos(camera.yaw) * std::cos(camera.tilt), -std::sin(camera.yaw) * std::cos(camera.tilt), -std::sin(camera.tilt)};
    const float arm = kArmFrom + (kArmTo - kArmFrom) * k;
    constexpr float kProbe = 12;
    const RayHit wall = level.world().raycast(target, target + back * (arm + kProbe));
    camera.eye = target + back * (wall.found ? std::max(0.f, (arm + kProbe) * wall.t - kProbe) : arm);
}

float App::darkness() const {
    if (test.dieAt > 0) return 0;  // to see the body
    return bots.fallen ? std::clamp((bots.fallen->tDeath - kDarkFrom) / kDarkTime, 0.f, 1.f) : 0;
}

WeaponButtons App::handsButtons(bool fire) const {
    WeaponButtons b;
    if (!alive) return b;
    b.shoot = fire && triggerReleased;
    b.toggleAim = settings.toggleAim > 0;
    b.toggleScope = test.on ? settings.toggleAim > 0 : settings.toggleScope > 0;
    b.reload = valid[ActReload];
    b.inspect = valid[ActInspect];
    b.aim = !ui.shopOpen && valid[ActAim] && !(rhythm && int(settings.musicRightClick) != 2);
    return b;
}

void App::updateWeapons() {
    shotErrors.advance(dt);
    changeHand();
    const World& world = level.world();
    bool fire = !(drill && drill->holds()) && (test.on ? testFires() : !ui.shopOpen && valid[ActFire]);
    if (rhythm && !test.on && !ui.shopOpen && !ui.menuOpen) {
        if (int(settings.musicOsuAuto) == 2) {
            osuK1WasDown = osuK2WasDown = osuRCWasDown = osuMouseWasDown = false;
            if (osuAutoAction.tap) {
                triggerReleased = true;
                weapon.tapNow = true;
                weapon.instantTap = true;
            }
            fire = osuAutoAction.tap;  // 1 clean shot per orb (holds filled via updateHold below)
        } else {
            const int k1 = int(settings.musicOsuKey1), k2 = int(settings.musicOsuKey2);
            const bool k1Down = k1 > 0 && k1 < kKeyCount && pressed[size_t(k1)];
            const bool k2Down = k2 > 0 && k2 < kKeyCount && pressed[size_t(k2)];
            const bool rcDown = int(settings.musicRightClick) == 1 && valid[ActAim];
            const bool mouseDown = settings.musicMouseShoot > 0 && valid[ActFire];
            const bool k1New = k1Down && !osuK1WasDown;
            const bool k2New = k2Down && !osuK2WasDown;
            const bool rcNew = rcDown && !osuRCWasDown;
            const bool mouseNew = mouseDown && !osuMouseWasDown;
            osuK1WasDown = k1Down;
            osuK2WasDown = k2Down;
            osuRCWasDown = rcDown;
            osuMouseWasDown = mouseDown;
            if (k1New || k2New || rcNew || mouseNew) {
                triggerReleased = true;
                weapon.tapNow = true;
            }
            fire = mouseDown || k1Down || k2Down || rcDown;
        }
    } else {
        osuK1WasDown = osuK2WasDown = osuRCWasDown = osuMouseWasDown = false;
    }
    if (botsActive()) {
        hearSteps(camera.eye);
        const bool stood = !bots.fallen;
        suffer(camera.eye);
        if (stood && bots.fallen) placeCamera();  // in this same image the eyes are already out of the head
    }
    if (!fire) triggerReleased = true;
    const WeaponButtons buttons = test.on && test.keys.empty() ? testButtons(fire) : handsButtons(fire);
    const auto state = [&](float weaponSpeed) {
        const float speed = player.rope ? std::sqrt(dot(player.vel, player.vel)) : horizontalSpeed(player);
        return ShotState{.speed = speed / (settings.mov.maxSpeed * weaponSpeed), .onGround = player.onGround,
            .crouched = player.height < settings.mov.height - 1, .onRope = player.rope != nullptr};
    };
    weapon.walking = shown.vel;
    weapon.slowly = knife.slowly = slowly;
    const float most = settings.mov.maxSpeed * (player.height < settings.mov.height - 1 ? settings.mov.crouchFactor
                                                   : slowly                              ? settings.mov.walkFactor
                                                                                         : 1.f);
    weapon.pace = horizontalSpeed(player) / (most * weapon.speed());
    knife.pace = horizontalSpeed(player) / (most * (knife.ready() ? knife.speed() : 1.f));
    if (usesAbilities()) handsPace = horizontalSpeed(player) / (most * abilities->weaponFactor());
    playAbilities();
    const bool free = defuse.since < 0 && !abilityInHand();
    const Aim from = aim();
    weapon.rates = mods.rules[RuleFireRate];
    const bool rhythmNoRecoil = rhythm && (settings.musicNoRecoil > 0 || int(settings.musicOsuAuto) == 2);
    weapon.noRecoil = rhythmNoRecoil;
    weapon.recoils = rhythmNoRecoil ? 0.f : mods.rules[RuleRecoil];
    weapon.spreads = rhythmNoRecoil ? 0.f : mods.rules[RuleSpread];
    weapon.reloads = mods.rules[RuleReload];
    weapon.mutesShots = mods.rules[RuleMuteWeapon] > 0 || (rhythm && settings.musicGunSound <= 0);
    weapon.muteShot = rhythm && settings.musicGunSound <= 0;
    if (hand == 2 && knife.ready() && free) {
        knife.walking = shown.vel;
        knifeEye = from.eye;
        knifeDir = {std::cos(from.yaw) * std::cos(from.pitch), std::sin(from.yaw) * std::cos(from.pitch), std::sin(from.pitch)};
        knife.update(dt, buttons, state(knife.speed()), from.eye, from.yaw, from.pitch, world, sound);
    }
    if (rhythm && !test.on && !ui.shopOpen && !ui.menuOpen) {
        const Vec3 aimDir{std::cos(from.yaw) * std::cos(from.pitch), std::sin(from.yaw) * std::cos(from.pitch), std::sin(from.pitch)};
        const bool holdActive = int(settings.musicOsuAuto) == 2 ? (osuAutoAction.tap || osuAutoAction.hold) : fire;
        rhythm->updateHold(from.eye, aimDir, dt, holdActive);
    }
    weapon.infiniteReserve = mode->endlessReserve(settings) || mods.rules[RuleInfiniteReserve] > 0;
    if ((mode->endlessMagazine(settings) || mods.rules[RuleInfiniteAmmo] > 0) && weapon.ready()) weapon.bullets = weapon.num().magazine;
    if (hand != 2 && free)
        weapon.update(dt, buttons, state(weapon.ready() ? weapon.num().speed : settings.mov.weaponFactor), from.eye, from.yaw, from.pitch,
            world, sound);
    else
        weapon.rest(dt);
    modShots();
    // the scope that has just opened or closed is of this same image: one frame late, the weapon came back with the view still zoomed
    if (!bots.fallen) camera.fovH = zoomedFov();
    // looking for the sun through a whole map is slow: again only after some steps
    if (const Vec3 moved = camera.eye - sunFrom; level.hasSun() && dot(moved, moved) > 25 * 25) {
        sunTarget = world.raycast(camera.eye, camera.eye + level.map.sun * 30000).found ? 0.f : 1.f;
        sunFrom = camera.eye;
    }
    sunVisible += (sunTarget - sunVisible) * std::min(1.f, dt * 8);
    if (ui.shopOpen) triggerReleased = false;
}
