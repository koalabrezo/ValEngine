#include "game/abilities/clove.h"
#include "game/abilities/yoru.h"
// Keys, player movement and weapon, once per frame.
#include "app/app.h"
#include "game/ui/language.h"
#include <algorithm>
#include <cmath>
#include <utility>

namespace {
    constexpr float kRad = .0174532925f;
}

void App::readKeys() {
    const auto previousPressed = pressed;
    const bool inputTest = test.on && (test.action == "weaponcycle" || test.action == "bindmouse" || test.action == "bindkeys");
    if (inputTest)
        for (FakeKey& key : test.keys) {
            if (key.from < 0 || elapsed() < key.from) continue;
            key.from = -1;
            if (isWheel(key.k))
                SendMessageW(window, WM_MOUSEWHEEL, MAKEWPARAM(0, key.k == kWheelUp ? WHEEL_DELTA : -WHEEL_DELTA), 0);
            else if (key.k == VK_MBUTTON)
                SendMessageW(window, WM_MBUTTONDOWN, MK_MBUTTON, 0);
            else if (test.action == "bindkeys") {
                const auto event = [&](int k, UINT type) {
                    const int vk = k == kNumpadEnter ? VK_RETURN : k;
                    const auto scan = MapVirtualKeyW(UINT(vk), MAPVK_VK_TO_VSC_EX);
                    const LPARAM data = 1 | LPARAM((scan & 255) << 16)
                        | (k == kNumpadEnter || (scan >> 8) == 0xE0 ? 1L << 24 : 0L);
                    SendMessageW(window, type, WPARAM(vk), data);
                };
                const int mods = bindingModifiers(key.k), k = bindingKey(key.k);
                const int modifiers[][2] = {{ModCtrl, VK_LCONTROL}, {ModShift, VK_LSHIFT}, {ModAlt, VK_LMENU}, {ModWin, VK_LWIN}};
                for (const auto& modifier : modifiers) if (mods & modifier[0]) event(modifier[1], WM_KEYDOWN);
                if (isWheel(k)) SendMessageW(window, WM_MOUSEWHEEL, MAKEWPARAM(0, k == kWheelUp ? WHEEL_DELTA : -WHEEL_DELTA), 0);
                else if (k == VK_MBUTTON) SendMessageW(window, WM_MBUTTONDOWN, MK_MBUTTON, 0);
                else if (k == VK_VOLUME_UP) SendMessageW(window, WM_APPCOMMAND, WPARAM(window), LPARAM(APPCOMMAND_VOLUME_UP) << 16);
                else { event(k, WM_KEYDOWN); event(k, WM_KEYUP); }
                for (const auto& modifier : modifiers) if (mods & modifier[0]) event(modifier[1], WM_KEYUP);
            }
        }
    if (playing() && !test.on && !ui.shopOpen) {
        RECT r;
        GetClientRect(window, &r);
        MapWindowPoints(window, nullptr, reinterpret_cast<POINT*>(&r), 2);
        ClipCursor(&r);
    } else if (!ui.unattended) ClipCursor(nullptr);

    mouseX = std::exchange(ui.mouseX, 0);
    mouseY = std::exchange(ui.mouseY, 0);
    if (test.on) mouseX = mouseY = 0;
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
    for (int q = 1; q < 255; q++) {
        const bool justPressed = std::exchange(ui.keyPressed[size_t(q)], false);
        const bool down = q == VK_RETURN ? ui.enterHeld : (GetAsyncKeyState(q) & 0x8000) != 0;
        pressed[size_t(q)] = !test.on && ui.focused && (justPressed || down);
    }
    const bool numpadPressed = std::exchange(ui.keyPressed[kNumpadEnter], false);
    pressed[kNumpadEnter] = !test.on && ui.focused && (numpadPressed || ui.numpadEnterHeld);
    const bool middlePressed = std::exchange(ui.middlePressed, false) && ((ui.focused && !test.on) || inputTest);
    pressed[VK_MBUTTON] |= middlePressed;
    for (int q = 0; q < 2; q++) {
        const long turns = std::exchange(ui.wheel[q], 0);
        // with the chat open the wheel is only its own
        const bool scrolls = chatOpen && chatShows() && !ui.shopOpen;
        if (scrolls && turns) gameHud.scrollChat(float(q ? -turns : turns));
        pressed[size_t(kWheelUp + q)] = turns > 0 && !scrolls && (!test.on || inputTest);
    }
    if (!inputTest)
        for (const FakeKey& q : test.keys)
            if (elapsed() >= q.from && elapsed() < q.until) pressed[size_t(q.k)] = true;
    const auto& menuKeys = settings.keys.t[ActMenu];
    const bool menuDown = settings.keys.first(ActMenu) ? std::any_of(menuKeys.begin(), menuKeys.end(), [&](int key) { return bindingDown(key, pressed); })
        : pressed[VK_ESCAPE] && (pressed[VK_LSHIFT] || pressed[VK_RSHIFT]);
    const bool menuPressed = !std::exchange(ui.menuKeyDown, menuDown) && menuDown;
    if (menuPressed && ((ui.focused && !test.on) || (test.on && test.action=="custom-duel-runtime")) && ui.captureAction < 0 && !ui.holdsEscape) {
        if (ui.shopOpen) ui.shopOpen = false;
        else ui.menuOpen = !ui.menuOpen;
    }
    valid = held = clicked = {};
    for (size_t q = 0; q < kActionCount; q++) {
        bool turned = false, middleClick = false, newlyPressed = false;
        for (int tc : settings.keys.t[q])
            if (bindingDown(tc, pressed)) {
                (isWheel(bindingKey(tc)) ? turned : held[q]) = true;
                middleClick |= bindingKey(tc) == VK_MBUTTON && middlePressed;
                newlyPressed |= !bindingDown(tc, previousPressed);
            }
        valid[q] = held[q] || turned;
        // with the buy menu open the player still walks, as in the game; the mouse and the other keys are of the menu
        const bool moves = q <= ActWalk || q == ActShop;
        if (typing || ui.menuOpen || (ui.shopOpen && !moves)) valid[q] = held[q] = false;
        clicked[q] = valid[q] && (turned || middleClick || newlyPressed || !wasValid[q]);
    }
    wasValid = valid;
    if (clicked[ActChat] && chatShows()) chatOpen = !chatOpen;
    modKeys();
    if (pressed[VK_LBUTTON] || pressed[VK_RBUTTON]) ui.captureRest = ui.captureRest ? 3 : 0;
    else if (ui.captureRest) ui.captureRest--;
    if (ui.captureAction >= 0) captureKey();
    if (!ui.menuOpen && hasWeapons && clicked[ActShop]) ui.shopOpen = !ui.shopOpen && !editor && !duelEditor.editing() && mayBuy();
}

// Choosing a key in the menu: waits for everything to be released and takes the first.
void App::captureKey() {
    const int input = std::exchange(ui.captureInput, 0);
    if (!ui.menuOpen) {
        ui.captureAction = -1;
        return;
    }
    int which = input;
    if (!which && !ui.captureModifier) {
        for (int q = 1; q < kKeyCount && !which; q++)
            if (pressed[size_t(q)] && !keyModifier(q))
                which = q;
        if (!ui.captureReleased) {
            ui.captureReleased = !which;
            return;
        }
    }
    if (which) {
        const int key = bindingKey(which) == VK_BACK ? 0 : which;
        if (ui.captureAction < kActionCount) settings.keys.bind(ui.captureAction, ui.captureSlot, key);
        else if (const ModFile* f = modFile(mods.open)) if (const ModOption* o = f->option(mods.keyOf)) setMod(*f, *o, float(bindingKey(key)));
        if (ui.captureAction < kActionCount && test.on && (test.action == "bindmouse" || test.action == "bindkeys"))
            std::ofstream(test.folder / L"bound-mouse.txt", std::ios::app)
                << kActionInfos[size_t(ui.captureAction)].lookupKey << ' ' << ui.captureSlot << ' ' << key << '\n';
        ui.captureAction = -1;
        ui.captureModifier = ui.captureMods = 0; ui.captureRest = 3;
    }
}

Command App::handsCommand() {
    Command c;
    const float g = ui.shopOpen || (usesAbilities()&&abilities->mapTargeting()) ? 0.f : degreesPerCount(settings.sens, 1 + ((weapon.hasScope() ? settings.scopeSens : settings.adsSens) - 1)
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
        const int before = hand;
        const int turn = int(clicked[ActNextWeapon]) - int(clicked[ActPreviousWeapon]), wanted = turn
            ? slotAfter(hand, turn, settings.cycleWraps > 0, {!loadout[0].empty(), !loadout[1].empty(), true}) : -1;
        for (int q = 0; q < 2; q++)
            if ((clicked[size_t(ActPrimary + q)] || wanted == q) && hand != q && !loadout[size_t(q)].empty()) {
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
        if (test.on && test.action == "weaponcycle" && hand != before) std::ofstream(test.folder / L"weapon-cycle.txt", std::ios::app) << before << ' ' << hand << '\n';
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
    if(customDuelConfig()){bots.rules.living=1;bots.rules.shootBack=alive&&!drill->holds();bots.rules.everyone=false;bots.rules.knowsPlayer=false;if(settings.botsGun>=0)bots.rules.guns={BotGun(int(settings.botsGun))};}
    if(isoDomain){bots.rules.living=1;bots.rules.respawn=999.f;bots.rules.mode=StandStill;bots.rules.shootBack=isoDomain->shootBack&&isoCanFight();}
    if (test.on) rhythm ? testRhythm() : testHunt();
    if(test.on&&test.hasGameplayAim&&!test.gameplayAimApplied&&elapsed()>2.0){
        yaw=std::remainder(test.aimYawPitch[0],360.f)*kRad;
        pitch=std::clamp(test.aimYawPitch[1],-89.f,89.f)*kRad;
        test.gameplayAimApplied=true;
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
        const auto others = botsActive()&&!(usesAbilities()&&(abilities->cloaked()||(dynamic_cast<const Clove*>(abilities.get())&&static_cast<const Clove*>(abilities.get())->ghosting()))) ? bots.bodies() : std::vector<OtherBody>{};
        modNow("on_step", kStep);
        if (ownMovement()) {
            stepAbilities(c);
            if (drill) drill->confine(player);
            if (player.onGround) mods.floor = player.pos.z;
            if (botsActive()&&(!isoDomain||isoCanFight())) bots.step(world, player, settings.mov);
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
        if(isoDomain&&!isoCanFight()){pushed.forward=pushed.side=0;pushed.jump=pushed.jumpHeld=false;player.vel={};}
        stepMovement(player, pushed, mov, world, kStep, &others);
        if (abilities && (abilities->remote()||(agentInUse=="Rift"&&abilities->shadowTargeting()))) {
            Command requested = c; requested.jumpHeld = held[ActJump] && alive;
            stepAbilities(requested);
        } else stepAbilities(pushed);
        if (drill) drill->confine(player);
        playSteps(c, mov);
        if(!isoDomain)stepPortals();
        if (botsActive()) {
            bots.utilityTarget=usesAbilities()?abilities->utilityTarget():std::nullopt;
    bots.utilityTargets=usesAbilities()?abilities->utilityTargets():std::vector<UtilityTargetInfo>{}; bots.playerCloaked=usesAbilities()&&abilities->cloaked();
            bots.utilityRadius=usesAbilities()?abilities->utilityRadius():0.f;bots.utilityId=usesAbilities()?abilities->utilityId():-1;
            if(!isoDomain||isoCanFight())bots.step(world, player, settings.mov);
        } else bots.stepFallen(world, player, kStep);
    }
    if(!isoDomain)feelExplosion();
    if(!isoDomain)leaveFallZones();
    if(!isoDomain)stepParts();
    if(!isoDomain)lightPortals();
    if(!isoDomain)showCrossings();
    lookAhead(c, mov);
    if(!isoDomain)stepRopes();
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
        if(!defuse.planting)c.crouch = true;
    }
    const auto others = botsActive()&&!(usesAbilities()&&(abilities->cloaked()||(dynamic_cast<const Clove*>(abilities.get())&&static_cast<const Clove*>(abilities.get())->ghosting()))) ? bots.bodies() : std::vector<OtherBody>{};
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
    if(duelEditor.editing()){drawAlpha=float(stepTime/kStep);camera={duelEditor.eye(),duelEditor.yaw(),duelEditor.pitch(),103};return;}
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
    const Deviation recoil = weapon.ready()&&!(usesAbilities()&&abilities->remote()) ? weapon.camera() : Deviation{};
    camera.eye = shown.pos + Vec3{0, 0, shown.eye + shown.smooth};
    if (usesAbilities() && alive) if (const auto remote = abilities->remoteEye()) camera.eye = *remote;
    camera.yaw = yaw + recoil.lateral * .0174532925f;
    camera.tilt = std::min(pitch + recoil.vertical * .0174532925f, 1.553f);
    camera.fovH = zoomedFov();
    if(shadowView()){if(const auto eye=abilities->shadowPosition()){shadowCamera=camera;shadowCamera.eye=*eye;shadowCamera.fovH=103;
        if(const auto aim=abilities->shadowAim()){const auto d=*aim-*eye;shadowCamera.yaw=std::atan2(d.y,d.x);shadowCamera.tilt=std::atan2(d.z,std::hypot(d.x,d.y));}}}
    if (bots.fallen) leaveBody();
    modCamera();
}

float App::zoomedFov() const { const float zoom=usesAbilities()&&abilities->takesHands()?abilities->abilityZoom():weapon.zoom();return 2 * std::atan(std::tan(103 * .00872664626f) / std::max(1.f,zoom)) * 57.2957795f * mods.rules[RuleFov]; }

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
    b.aim = !ui.shopOpen && valid[ActAim];
    return b;
}

void App::updateWeapons() {
    if(isoDomain){hand=isoDomain->hand;previousHand=isoDomain->previousHand;}
    shotErrors.advance(dt);
    changeHand();
    const World& world = level.world();
    const bool fire = (!isoDomain||isoCanFight()) && !(drill && drill->holds()) && (test.on ? testFires() : !ui.shopOpen && valid[ActFire]);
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
    weapon.recoils = mods.rules[RuleRecoil];
    weapon.spreads = mods.rules[RuleSpread];
    weapon.reloads = mods.rules[RuleReload];
    weapon.mutesShots = mods.rules[RuleMuteWeapon] > 0;
    if (hand == 2 && knife.ready() && free) {
        knife.walking = shown.vel;
        knifeEye = from.eye;
        knifeDir = {std::cos(from.yaw) * std::cos(from.pitch), std::sin(from.yaw) * std::cos(from.pitch), std::sin(from.pitch)};
        knife.update(dt, buttons, state(knife.speed()), from.eye, from.yaw, from.pitch, world, sound);
    }
    weapon.infiniteReserve = !isoDomain&&(mode->endlessReserve(settings) || mods.rules[RuleInfiniteReserve] > 0);
    if (!isoDomain&&(mode->endlessMagazine(settings) || mods.rules[RuleInfiniteAmmo] > 0) && weapon.ready()) weapon.bullets = weapon.num().magazine;
    if (hand != 2 && free)
        weapon.update(dt*(usesAbilities()?abilities->weaponTimeFactor(weapon.reloading(),!weapon.ready()):1.f), buttons, state(weapon.ready() ? weapon.num().speed : settings.mov.weaponFactor), from.eye, from.yaw, from.pitch,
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
