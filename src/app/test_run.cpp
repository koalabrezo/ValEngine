#include "game/abilities/miks.h"
#include "game/abilities/clove.h"
#include "game/abilities/astra.h"
// What only exists with --test: fake hands, sequences of actions and the files with the results. docs/TESTING.md explains each
// variable.
#include "app/app.h"
#include "game/ui/language.h"
#include "engine/assets/data_names.h"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <sstream>
#include <utility>

// Settings the environment asks for, before the bots spawn.
void App::testSettings() {
    if (!test.blood.empty()) settings.blood = test.blood[0] == '1' ? 1.f : 0.f;
    if (!test.voices.empty()) settings.narration = test.voices[0] == '1' ? 1.f : 0.f;
    if (!test.left.empty()) settings.leftHanded = test.left[0] == '1' ? 1.f : 0.f;
    if (!test.tracers.empty()) settings.tracers = test.tracers[0] == '1' ? 1.f : 0.f;
    if (test.shootingError) settings.shootingError = float(test.shootingError);
    char variant[8]{};
    size_t n = 0;
    getenv_s(&n, variant, "VAL_VARIANT");
    if (n) {
        WeaponEffects::playerVariant = std::atoi(variant);
        weapon.clearKills();  // the weapon read at start already wore the first one
    }
    if (!test.hrtf.empty()) settings.hrtf = test.hrtf[0] == '1' ? 1.f : 0.f;
    if (!test.volumes.empty()) std::istringstream(test.volumes) >> settings.effectsVolume >> settings.speechVolume;
    if (!test.speakers.empty()) settings.speakers = test.speakers[0] == '1' ? 1.f : 0.f;
    settings.botsEnabled = test.bots.empty() ? 0.f : 1.f;
    if (!test.bots.empty()) settings.botsCount = float(std::atof(test.bots.c_str()));
    const auto has = [&](char c) { return test.botsMode.find(c) != std::string::npos; };
    settings.botsNear = has('p');
    if (has('c')) settings.botsHitboxes = 1;
    if (has('x')) settings.botsMode = 1;
    for (char m : test.botsMode)
        if (m >= '0' && m <= '4') settings.botsMode = float(m - '0');
    if (has('s')) settings.outline = 0;
    if (has('h')) settings.showHud = 0;
    if (has('m')) settings.showChat = 0;
    if (has('b')) settings.killBanner = 0;
    settings.botsShoot = has('a');
    settings.drillAutoAdvance = 0;  // test menus never leave automatically unless specifically requested
    char automatic[8]{};
    size_t autoN = 0;
    getenv_s(&autoN, automatic, "VAL_AUTO_ADVANCE");
    if (autoN) settings.drillAutoAdvance = float(std::clamp(std::atoi(automatic), 0, 2));
    if (test.botRank >= 0) settings.botsRank = float(test.botRank);
    if (test.action == "invulnerability" || test.action == "invulnerability-spike") {
        char enabled[2]{};
        size_t count = 0;
        getenv_s(&count, enabled, "VAL_INVULNERABLE");
        settings.invulnerable = enabled[0] == '1';
    }
    if (!test.crosshairCode.empty() && !parseCode(test.crosshairCode, settings.crosshairs[0], crosshairNotice))
        std::ofstream(test.folder / L"crosshair.txt") << crosshairNotice;
    settings.musicVideo = settings.editorVideo = test.songVideo;
    if (test.tab >= 0) {
        page = std::min(test.tab, kPages - 1);
        subpage[size_t(page)] = test.subtab;
    }
    copyLabel(filter, textOf(test.skinSearch));
    if (test.collection == "Agent") shelf.agents = true;
    else {
        // weapon, or weapon/file of a skin
        const size_t bar = test.collection.find('/');
        shelf.weapon = test.collection.substr(0, bar);
        if (bar != std::string::npos)
            for (const Skin& k : skinsOf(shelf.weapon))
                if (skinFile(dataFolder, k).stem() == test.collection.substr(bar + 1)) shelf.color = k.color;
    }
    if (test.action == "weaponcycle") {
        settings.keys.bind(ActMelee, 1, VK_MBUTTON);
        char lock[2]{};
        size_t count = 0;
        getenv_s(&count, lock, "VAL_WEAPON_CYCLE_LOCK");
        settings.cycleWraps = lock[0] != '1';
    } else if (test.action == "bindmouse" || test.action == "bindkeys") {
        ui.menuOpen = true;
        page = ControlsPage;
        chatOpen = true;
    } else {
        for (const FakeKey& k : test.keys)
            if (isWheel(k.k) && !test.wheelTakes) settings.keys.bind(ActJump, 1, k.k);
    }
    if (test.toggle) settings.toggleCrouch = settings.toggleAim = 1;
}

// "g" in VAL_BOTS_MODE: crouched bots. Action "hunt": aims at the head of the nearest living bot.
void App::testHunt() {
    if(test.action=="kayo-down"&&elapsed()>=5.3&&abilities&&abilities->ultimate.active){test.action="kayo-down-applied";settings.invulnerable=0;BotShot shot;shot.from=player.pos+Vec3{200,0,165};shot.dist=200;shot.damage=180;shot.dir={-1,0,0};bots.shots.push_back(shot);suffer(camera.eye);}
    const bool retry = test.action == "retry-menu" && elapsed() >= 3.4;
    if (retry || (test.action == "invulnerability" && elapsed() >= .4)) {
        test.action = retry ? "retry-menu-applied" : "invulnerability-applied";
        BotShot shot;
        shot.from = player.pos + Vec3{200, 0, 165};
        shot.dist = 200;
        shot.damage = 150;
        shot.dir = {-1, 0, 0};
        bots.shots.push_back(shot);
        suffer(camera.eye);
    }
    if (test.botsMode.find('g') != std::string::npos)
        for (Bot& b : bots.list) b.crouched = true;
    for (size_t i = 0; i < bots.list.size() && !test.botGuns.empty(); i++)
        for (int g = 0; g < kBotGuns; g++)
            if (test.botGuns[i % test.botGuns.size()] == gunName(BotGun(g))) bots.list[i].gun = BotGun(g);
    if (test.botsReload >= 0)
        for (Bot& b : bots.list) b.tReload = test.botsReload;
    if (test.botAway > 0 && !bots.list.empty()) {
        const Bot& b = bots.list[0];
        const float g = b.yaw + test.botSide * .0174532925f;
        test.camera.eye = b.j.pos + Vec3{std::cos(g) * test.botAway, std::sin(g) * test.botAway, 165};
        test.camera.yaw = g + 3.14159265f;
        test.camera.tilt = 0;
        test.hasCamera = true;
    }
    if(elapsed()>3.6&&(agentInUse=="Thorne"||agentInUse=="Guide"||agentInUse=="Grenadier")&&!bots.practiceAlly){
        char ally[8]{};size_t actual=0;getenv_s(&actual,ally,"VAL_PRACTICE_ALLY");if(actual>1)makePracticeAlly(ally[0]=='2');
    }
    if (test.hasGameplayAim || (test.action != "hunt" && test.action != "ability-hunt" && test.action != "clove-positive" && test.action != "clove-expiry") || !botsActive()) return;
    const Vec3 eye = player.pos + Vec3{0, 0, player.eye};
    float best = 1e9f;
    const int headBone = int(std::find(bots.skeleton.names.begin(), bots.skeleton.names.end(), "Head")
        - bots.skeleton.names.begin());
    for (const Bot& b : bots.list)
        if (b.alive) {
            const Matrix ca = bots.bones(b, drawAlpha)[size_t(headBone)];
            const Vec3 d = Vec3{ca[12], ca[13], ca[14]} + Vec3{0, 0, 6} - eye;
            const float n = std::sqrt(dot(d, d));
            if (n < best) {
                best = n;
                yaw = std::atan2(d.y, d.x);
                pitch = std::asin(d.z / n);
            }
        }
}

// VAL_CLICKS: the mouse over the menus and the editor.
void App::testClicks() {
    ImGuiIO& io = ImGui::GetIO();
    const float t = float(elapsed());
    for (FakeClick& c : test.clicks) {
        if (c.button == 2) {
            // the wheel, once: how far, and 1 to hold Alt
            if (t < c.from || t > c.until) continue;
            io.AddMousePosEvent(c.x0, c.y0);
            io.AddKeyEvent(ImGuiMod_Alt, c.y1 > 0 && t < c.until - .1f);
            if (t >= (c.from + c.until) / 2 && c.x1 != 0) io.AddMouseWheelEvent(0, std::exchange(c.x1, 0.f));
            continue;
        }
        // the mouse arrives a little before pressing
        if (t < c.from - .1f || t > c.until + .1f) continue;
        const float f = std::clamp((t - c.from) / (c.until - c.from), 0.f, 1.f);
        io.AddMousePosEvent(c.x0 + (c.x1 - c.x0) * f, c.y0 + (c.y1 - c.y0) * f);
        io.AddMouseButtonEvent(c.button, t >= c.from && t < c.until);
    }
}

// "hunt" in the rhythm mode: aims at the next orb and shoots at its timing.
void App::testRhythm() {
    Vec3 target;
    if (test.action != "hunt" || !rhythm->nextTarget(target)) return;
    const Vec3 d = target - (player.pos + Vec3{0, 0, player.eye});
    yaw = std::atan2(d.y, d.x);
    pitch = std::asin(d.z / std::sqrt(dot(d, d)));
}

bool App::testFires() const {
    if (rhythm && test.action == "hunt") return rhythm->wantsShot();
    const std::string& ac = test.action;
    const double at = elapsed();
    if (!test.keys.empty() && valid[ActFire]) return true;
    if (ac == "aimshoot") return at > 2.6 && at < 2.66;
    if (ac == "shootaim") return at > 2 && at < 2.06;
    if (ac == "hunt") return at > 1.5 && std::fmod(at, .45) < .05;
    return ac.starts_with(names::kShoot) && at > 2 && (ac != names::kShootRelease || at < 3.2);
}

WeaponButtons App::testButtons(bool fire) {
    const std::string& ac = test.action;
    const double at = elapsed();
    const auto between = [&](double from, double until) { return at > from && at < until; };
    const int magazine = weapon.ready() ? weapon.num().magazine : 0;
    if (ac == names::kReload && !testReloaded && at > 1.8 && !weapon.reloading()) {
        weapon.bullets = std::max(0, magazine - 3);
        testReloaded = true;
    }
    if (ac == names::kReloadEmpty && !testReloaded && at > 1.8) {
        weapon.bullets = 0;
        testReloaded = true;
    }
    WeaponButtons b;
    b.shoot = fire && triggerReleased && alive;
    b.toggleAim = settings.toggleAim > 0;
    b.toggleScope = settings.toggleAim > 0 || ac.ends_with("aim2");
    b.reload = ac == names::kReload && at > 1.8 && weapon.bullets < magazine;
    b.aim = ac.ends_with(names::kAim) || (ac == "aimshoot" && between(1.9, 2)) || (ac == "shootaim" && between(2.4, 2.5))
        || (ac.ends_with("aim2") && (between(2, 2.1) || between(2.3, 2.4)))
        || (ac == names::kShootAlt && at > 2 && std::fmod(at, 1.) < .1);
    if (ac == names::kShootAlt) b.shoot = false;
    if (ac.starts_with(names::kShoot) && weapon.ready() && (!weapon.num().automatic || weapon.num().alt.burst))
        b.shoot = b.shoot && std::fmod(at, .1) < .05;
    if (ac == "twothenalt") {
        // two quick clicks and the alternate fire right after, faster than the weapon shoots
        b.shoot = between(2, 2.03) || between(2.07, 2.1);
        b.aim = between(2.13, 2.16);
    }
    b.inspect = (ac == names::kInspect || ac.starts_with("cut")) && between(1.5, 1.6);
    if (ac == "cutaim") b.aim = at > 2.8;
    if (ac == names::kShootAndEquip) b.aim = between(2.3, 3.1);
    if (ac == "cutshot") b.shoot = between(test.shotAt, test.shotAt + .05);
    return b;
}

void App::testSequence() {
    // Timed physical inputs are scheduled only AFTER native bot damage and genuine Clove states.
    // No injected BotShot, fake death, fake kill, fake ability state, or HP mutation.
    if(test.on&&(test.action=="clove-positive"||test.action=="clove-expiry")&&agentInUse=="Smonk"){
        if(auto* clove=dynamic_cast<Clove*>(abilities.get())){
            static bool configured=false,confirmed=false,fired=false;const float t=float(elapsed());
            if(!std::exchange(configured,true)){settings.invulnerable=0;settings.endlessAbilities=0;settings.healOnKill=2;}
            const std::string phase=clove->timerLabel();
            if(!confirmed&&clove->postDeathRuse()&&clove->returnImmune()&&phase=="NOT DEAD YET"&&life<=1.f){
                confirmed=true;test.keys.push_back({88,t+.12f,t+.27f});
            }
            if(confirmed&&!fired&&phase=="KILL OR ASSIST"&&alive){
                fired=true;
                if(test.action=="clove-positive")test.keys.push_back({VK_LBUTTON,t+.18f,t+2.7f});
            }
        }
    }
    // Test-only reproducible injured start; no fake kills, soul orbs, or ability input are injected.
    if(test.on&&test.reynaKillFixture&&agentInUse=="Vampire"&&alive&&usesAbilities()&&elapsed()>=1.2){
        static bool prepared=false;
        if(!std::exchange(prepared,true)){settings.healOnKill=2;settings.endlessAbilities=0;life=100.f;abilityHealed=0.f;}
    }
    #include "app/deathmatch_cheats_runtime.inc"
    #include "app/deathmatch_cheats_combined.inc"
    #include "app/deathmatch_ability_transitions.inc"
    #include "app/miks_ally_runtime.inc"
    #include "app/wingman_objective_runtime.inc"
    #include "app/manual_plant_runtime.inc"
    #include "app/drills/custom_duel_spawn_keys.inc"
    #include "app/drills/custom_duel_spawn_points.inc"
    #include "app/drills/custom_duel_spawn_circle.inc"
    #include "app/drills/custom_duel_difficulty.inc"
    #include "app/drills/custom_duel_runtime.inc"
    weapon.noEffects = test.noEffects;
    size_t n = 0;
    char left[16];
    if (!getenv_s(&n, left, "VAL_LIFE") && n) life = float(std::atof(left));
    if (test.dieAt > 0 && !deaths && elapsed() > test.dieAt) {
        if (!test.weapon.empty()) loadout[0] = test.weapon, hand = 0;  // what it holds is what it falls with
        life = 0;
        die(Body, {-std::cos(yaw), -std::sin(yaw), 0});
        placeCamera();
    }
    if (testStep < test.sequence.size() && elapsed() > test.sequence[testStep].second)
        (hand == 2 ? knife : weapon).test(test.sequence[testStep++].first.c_str());
}

void App::testSound() {
    measures.maxVoices = std::max(measures.maxVoices, sound.sounding());
    measures.soundPeak = std::max(measures.soundPeak, sound.peak());
    if (!program.menuSounds.empty()) menuPeak = std::max(menuPeak, program.menuSound.peak());
    static float largest = 0;
    static double mark = 0;
    largest = std::max(largest, sound.peak());
    if (time - mark >= .5) {
        std::ofstream(test.folder / L"sound.txt", std::ios::app) << elapsed() << " voices " << sound.sounding() << " peak "
            << largest << "\n";
        largest = 0;
        mark = time;
    }
}

// VAL_HEAR: the step of a bot five meters away, from each direction in turn, always the same one. "turn" is ahead, and the head goes around once
// while it sounds. hear.wav is what came out, and hear.txt at which second of it each one was asked for.
void App::testHear() {
    if (test.hear.empty() || !hasSound) return;
    constexpr float kAway = 500, kTurn = .6f;  // cm, and seconds
    static size_t done = 0;
    static double turnsUntil = 0;
    const auto file = test.folder / L"hear.txt";
    surfaceSounds.expect(agentInUse);
    if (elapsed() > 2 && sound.recorded() == 0) sound.record(float(test.time) + 5, test.visible);
    if (time < turnsUntil) yaw += 6.2831853f * dt / kTurn;
    if (done == test.hear.size() || elapsed() < TestOptions::kHearFrom + TestOptions::kHearEvery * double(done)) return;
    const std::string& from = test.hear[done];
    pitch = 0;
    const Vec3 ahead{std::cos(yaw), std::sin(yaw), 0}, right{-std::sin(yaw), std::cos(yaw), 0}, up{0, 0, 1};
    const Vec3 to = from == "right" ? right : from == "left" ? right * -1 : from == "behind" ? ahead * -1 : from == "above" ? up : from == "below" ? up * -1 : ahead;
    const Vec3 at = camera.eye + to * kAway;
    if (from == "turn") turnsUntil = time + kTurn;
    std::ofstream f(file, done ? std::ios::app : std::ios::trunc);
    if (!done) f << "hrtf " << (sound.hasHrtf() ? "on" : "off") << " speakers " << (settings.mono() ? "mono" : "stereo") << '\n';
    f << from << ' ' << sound.recorded() << '\n';
    sound.listen(camera.eye, yaw, pitch);
    surfaceSounds.stepOf(sound, agentInUse, Foot::Run, groundSurface, kAway, directionOf(at, camera.eye), 0);
    done++;
}

// The match some skins react to, and the skin's kill counter.
void App::testMatch() {
    if (testMatchSet) return;
    testMatchSet = true;
    settings.loopKills = test.match.find('l') != std::string::npos;
    for (char c : test.match) if (c != 'l') (c == 'm' ? weapon.match.mvp : c == 'u' ? weapon.match.last : weapon.match.started) = true;
    for (int k = test.kills; k-- > 0;) celebrateKill(weapon);
}

// Strip of frames of an action, at exact instants. VAL_STRIP="equip 0.1 0.3 0.5". Another name in the middle cuts the action and
// starts that one: "inspect 3.5 shoot 0.1 0.25". With "time" nothing starts and the instants count from the beginning of the test.
void App::testStrip() {
    static std::string which;
    static std::vector<float> when;
    static std::map<size_t, std::string> cuts;
    static size_t done = 0;
    static bool started = false, wasRead = false;
    static double killedAt = 0;
    if (!wasRead) {
        wasRead = true;
        std::istringstream is(test.strip);
        is >> which;
        which = names::fromEnglish(which);
        for (std::string f; is >> f;)
            if (std::isalpha(static_cast<unsigned char>(f[0]))) cuts[when.size()] = names::fromEnglish(f);
            else when.push_back(float(std::atof(f.c_str())));
    }
    if (which.empty()) return;
    Weapon& inHand = hand == 2 ? knife : weapon;
    const bool isKill = which == names::kKill || which == names::kHead;
    test.time = 1e9;
    const bool byTime = which == "time";
    if (byTime) started = true;
    if (!started && elapsed() > 2.5 && inHand.ready()) {
        started = true;
        killedAt = time;
        char left[8]{};
        size_t n = 0;
        if (getenv_s(&n, left, "VAL_BULLETS"); n) inHand.bullets = std::atoi(left);
        if (isKill) {
            Weapon::match.victim = botRenderer.agents.anyPortrait();
            celebrateKill(inHand, which == names::kHead);
        } else inHand.test(which.c_str());
    } else if (started && done < when.size() && (byTime ? float(elapsed()) : isKill ? float(time - killedAt) : inHand.actionTime()) >= when[done]) {
        renderer.saveBmp((test.folder / (L"q" + std::to_wstring(done++) + L".bmp")).wstring());
        // what is alive in each frame
        std::ofstream(test.folder / L"strip.txt", done > 1 ? std::ios::app : std::ios::trunc) << "q" << done - 1 << " at "
            << inHand.actionTime() << '\n' << inHand.effectsList();
        if (cuts.contains(done)) inHand.test(cuts[done].c_str());
    }
    if (done == when.size()) test.time = 0;
}

// Tour of the map: VAL_TOUR="24" saves that many views from places one walks to, spread over the map and always the same ones.
void App::testTour() {
    static const int wanted = [] {
        char v[16]{};
        size_t n = 0;
        return getenv_s(&n, v, "VAL_TOUR") == 0 && n ? std::atoi(v) : 0;
    }();
    static std::vector<Vec3> eyes;
    static int at = -1, wait = 0;
    if (wanted <= 0 || !ways.valid()) return;
    test.time = 1e9;
    if (at >= wanted) {
        test.time = 0;
        return;
    }
    if (ways.wait_for(std::chrono::seconds(0)) != std::future_status::ready || elapsed() < 1) return;
    const Ways& there = *ways.get();
    if (there.empty()) {
        at = wanted;
        return;
    }
    if (eyes.empty()) {
        // each one is the farthest from those already taken
        std::vector<float> apart(there.size(), 1e30f);
        for (int next = 0; int(eyes.size()) < wanted;) {
            eyes.push_back(there.at(next));
            for (int i = 0; i < int(there.size()); i++) {
                const Vec3 d = there.at(i) - eyes.back();
                apart[size_t(i)] = std::min(apart[size_t(i)], dot(d, d));
            }
            next = int(std::max_element(apart.begin(), apart.end()) - apart.begin());
        }
        // from each one towards the middle of the map, where there is more to see
        Vec3 middle{};
        for (const Vec3& e : eyes) middle = middle + e * (1.f / float(eyes.size()));
        eyes.push_back(middle);
    }
    if (at >= 0 && ++wait < 6) return;
    if (at >= 0) {
        renderer.saveBmp((test.folder / (L"q" + std::to_wstring(at) + L".bmp")).wstring());
        std::ofstream(test.folder / L"tour.txt", at ? std::ios::app : std::ios::trunc) << at << ' ' << test.camera.eye.x << ' '
            << test.camera.eye.y << ' ' << test.camera.eye.z << ' ' << test.camera.yaw * 57.2957795f << '\n';
    }
    wait = 0;
    if (++at >= wanted) return;
    test.hasCamera = true;
    test.camera.eye = eyes[size_t(at)] + Vec3{0, 0, 165};
    const Vec3 to = eyes.back() - eyes[size_t(at)];
    test.camera.yaw = std::atan2(to.y, to.x);
    test.camera.tilt = -.1f;
}

void App::testFinish() {
    if(test.on&&(test.action=="clove-positive"||test.action=="clove-expiry")&&agentInUse=="Smonk"){
        if(const auto* clove=dynamic_cast<const Clove*>(abilities.get())){
            static double lastClove=-1;const double t=elapsed();
            if(lastClove<0||t-lastClove>=.05){
                const bool first=lastClove<0;lastClove=t;
                std::ofstream f(test.folder/L"clove-x-state.tsv",first?std::ios::trunc:std::ios::app);
                if(first)f<<"time\tphase\tlife\thealth\tarmor\talive\timmune\tghost\tpostDeath\tult_active\tult_charge\tkills\tshots_against\tdeaths\n";
                const auto hp=lifeAndArmor();
                f<<t<<'\t'<<clove->timerLabel()<<'\t'<<life<<'\t'<<hp.first<<'\t'<<hp.second<<'\t'<<alive<<'\t'<<clove->returnImmune()<<'\t'<<clove->ghosting()<<'\t'<<clove->postDeathRuse()<<'\t'<<clove->ultimate.active<<'\t'<<clove->ultimate.now<<'\t'<<scoreboard.kills<<'\t'<<measures.shotsAgainst<<'\t'<<deaths<<'\n';
            }
        }
    }
    if(test.on&&test.astraFixture&&agentInUse=="Rift"){
        if(const auto* a=dynamic_cast<const Astra*>(abilities.get())){
            const double t=elapsed();static double lastAstra=-1;
            if(lastAstra<0||t-lastAstra>=.05){
                const bool first=lastAstra<0;lastAstra=t;
                std::ofstream f(test.folder/L"astra-state.tsv",first?std::ios::trunc:std::ios::app);
                if(first)f<<"time\tastral\tstars_left\tstars_on_map\tready_stars\tclouds\tcloud_radius\twall\twall_preview\tbarriers\tQ_charge\tE_charge\tC_charge\tbot_x\tbot_y\tbot_z\tpull\tfragile\tconcussed\n";
                int stars=0,ready=0;for(const auto& x:a->thrown)if(x.id>0&&x.id<101){++stars;if(x.age>=1.4f)++ready;}
                const auto wall=a->wallVisual();
                const Bot* b=nullptr;for(const auto& x:bots.list)if(x.alive){b=&x;break;}
                f<<t<<'\t'<<a->astral()<<'\t'<<a->starCharges()<<'\t'<<stars<<'\t'<<ready<<'\t'<<a->clouds.size()<<'\t'<<(a->clouds.empty()?0:a->clouds.front().radius())<<'\t'<<bool(wall)<<'\t'<<(wall&&wall->preview)<<'\t'<<a->bulletBarriers.size()<<'\t'<<a->slots[AbilityQ].charges<<'\t'<<a->slots[AbilityE].charges<<'\t'<<a->slots[AbilityC].charges<<'\t'<<(b?b->j.pos.x:0)<<'\t'<<(b?b->j.pos.y:0)<<'\t'<<(b?b->j.pos.z:0)<<'\t'<<(b?b->astraPull:0)<<'\t'<<(b?b->fragile:0)<<'\t'<<(b?b->concussed:0)<<'\n';
            }
        }
    }
    if(test.on&&test.reynaKillFixture&&agentInUse=="Vampire"&&abilities){
        static double lastReynaSample=-1;const double t=elapsed();
        if(lastReynaSample<0||t-lastReynaSample>=.05){
            const bool first=lastReynaSample<0;lastReynaSample=t;
            std::ofstream trace(test.folder/L"reyna-kill-fixture.tsv",first?std::ios::trunc:std::ios::app);
            if(first)trace<<"time\tkills\tlife\thealth\tarmor\ttemporary\torbs\tQ_charges\tE_charges\ttether\timmune\tcloaked\tult_active\tblood_vision\tstim\tslot\talive\n";
            const auto hp=lifeAndArmor();const auto orbs=std::count_if(abilities->markers.begin(),abilities->markers.end(),[](const PracticeMarker& m){return m.kind==PracticeMarker::Orb;});
            trace<<t<<"\t"<<scoreboard.kills<<"\t"<<life<<"\t"<<hp.first<<"\t"<<hp.second<<"\t"<<abilities->temporaryHealth()<<"\t"<<orbs<<"\t"<<abilities->slots[AbilityQ].charges<<"\t"<<abilities->slots[AbilityE].charges<<"\t"<<bool(abilities->tetherTarget())<<"\t"<<abilities->returnImmune()<<"\t"<<abilities->cloaked()<<"\t"<<abilities->ultimate.active<<"\t"<<abilities->bloodVision()<<"\t"<<abilities->fireRateFactor()<<"\t"<<abilities->visualSlot()<<"\t"<<alive<<"\n";
        }
    }
    // Passive 20Hz rank observation. No bot or player state is changed, even in test mode.
    if(test.on&&test.botAiTrace&&!bots.list.empty()){
        static double lastSample=-1;const double t=elapsed();
        if(lastSample<0||t-lastSample>=.05){
            const bool first=lastSample<0;lastSample=t;
            std::ofstream trace(test.folder/L"bot-ai-trace.csv",first?std::ios::trunc:std::ios::app);
            if(first)trace<<"time,bot,configured_rank,effective_rank,alive,x,y,z,vx,vy,vz,aware,seen,fights,shooting,shot_count,magazine,crouched,yaw,life,mode,foe,hold_fire,duel_moves,player_x,player_y,player_z\n";
            const auto* duel=customDuelConfig();
            for(size_t i=0;i<bots.list.size();++i){const auto& b=bots.list[i];if(!b.exists)continue;
                trace<<t<<','<<i<<','<<bots.rules.tacticsRank<<','<<b.tacticsRank<<','<<b.alive<<','<<b.j.pos.x<<','<<b.j.pos.y<<','<<b.j.pos.z<<','<<b.j.vel.x<<','<<b.j.vel.y<<','<<b.j.vel.z<<','<<b.aware<<','<<b.seesPlayer<<','<<b.fights()<<','<<b.shooting<<','<<b.nShot<<','<<b.magazine<<','<<(b.j.height<175)<<','<<b.yaw<<','<<b.life<<','<<int(b.mode)<<','<<b.foe<<','<<b.holdsFire<<','<<(duel?int(duel->botMoves):-1)<<','<<player.pos.x<<','<<player.pos.y<<','<<player.pos.z<<"\n";
            }
        }
    }
    Vec3 &handMin = measures.handMin, &handMax = measures.handMax;
    if (elapsed() > 1.8 && weapon.ready()) {
        // how much the right hand moved
        const Vec3 q = weapon.hand();
        handMin = {std::min(handMin.x, q.x), std::min(handMin.y, q.y), std::min(handMin.z, q.z)};
        handMax = {std::max(handMax.x, q.x), std::max(handMax.y, q.y), std::max(handMax.z, q.z)};
    }
    if (static const double begin = now(); now() - begin > test.limit) {
        std::ofstream(test.folder / L"measurement.txt") << "ERROR gave up after " << test.limit << " s\n";
        ui.quit = true;
        return;
    }
    if (elapsed() <= test.time) return;
    if (!test.hear.empty() && !sound.saveRecording(test.folder / L"hear.wav")) std::ofstream(test.folder / L"hear.txt") << "ERROR nothing was recorded\n";
    if (drill) std::ofstream(test.folder / L"drill.txt") << "kills " << scoreboard.kills << " streak " << drill->number() << " of_skins "
        << Weapon::match.total << " in_round " << Weapon::match.inRound << '\n';
    if (const Deathmatch* d = deathmatch()) {
        std::ofstream f(test.folder / L"deathmatch.txt");
        f << "left " << *d->clock() << " goal " << d->goal() << " ended " << d->ended() << " packs " << d->packs().size() << " bullets " << weapon.bullets << " reserve " << weapon.reserve << " life " << life << " rewards " << matchMoment.rewards << " taken " << matchMoment.packs << '\n';
        for (const Deathmatch::Pack& p : d->packs()) f << "pack " << p.at.x << ' ' << p.at.y << ' ' << p.at.z << ' ' << p.left << '\n';
        for (const int who : d->standings()) f << d->placeOf(who) << ' ' << fighterOf(who).name << ' ' << d->fighter(who).kills << ' ' << d->fighter(who).deaths << ' ' << (who ? gunName(bots.list[size_t(who - 1)].gun) : "") << '\n';
    }
    if (rhythm) std::ofstream(test.folder / L"rhythm.txt") << rhythm->summary() << " kills " << weapon.match.total << " in_round " << weapon.match.inRound << '\n';
    if (parts.count()) {
        std::ofstream f(test.folder / L"parts.txt");
        for (size_t k = 0; k < parts.count(); k++) {
            const Box b = parts.box(int(k));
            f << level.map.parts[k].name << " up " << parts.moved(int(k)).z << " across " << std::hypot(parts.moved(int(k)).x, parts.moved(int(k)).y) << (parts.broken(int(k)) ? " broken" : " whole") << " from " << b.min.x << ' ' << b.min.y
              << ' ' << b.min.z << " to " << b.max.x << ' ' << b.max.y << ' ' << b.max.z << '\n';
            const Vec3 heard = partHeardAt(int(k));
            f << "  heard at " << heard.x << ' ' << heard.y << ' ' << heard.z << '\n';
            for (const PartCpu::Switch& s : level.map.parts[k].switches) f << "  switch at " << s.place.x << ' ' << s.place.y << ' ' << s.place.z << '\n';
        }
    }
    std::ofstream(test.folder / L"surfaces.txt") << surfaceSounds.played << "--- bullets\n" << bulletLog;
    std::ofstream(test.folder / L"ambience.txt") << ambience.list();
    std::ofstream(test.folder / L"voices.txt") << narrator.played;
    std::ofstream(test.folder / L"menu.txt") << "sounds " << cuesSaid << "peak " << menuPeak << "\n";
    const bool didSave = renderer.saveBmp((test.folder / L"capture.bmp").wstring());
    std::ofstream(test.folder / L"effects.txt") << (hand == 2 ? knife : weapon).effectsList() << "--- impacts\n" << impacts.list();
    std::ofstream(test.folder / L"measurement.txt") << "limit " << test.fps << " measured " << measures.frames / (elapsed()) << " worst1% "
        << worstFps << " speed " << measures.peakSpeed << " bot_head " << (bots.list.empty() ? 0.f : bots.head(bots.list[0]))
        << " swap_ms " << weapon.readMs() << " impacts " << impacts.isReady() << " \"" << impactsError << "\" marks "
        << impacts.count() << " surface " << impacts.lastSurface << " deviation " << impacts.deviation << " table "
        << impacts.lastTable << " yaw " << yaw * 57.2957795f << " hand " << hand << " height " << player.height << " aiming "
        << weapon.aiming() << " image " << didSave << " pos " << player.pos.x << ' ' << player.pos.y << ' ' << player.pos.z << " ground "
        << player.onGround << " calls " << scene.calls << " pieces " << scene.visiblePieces << " draw_cpu_ms " << measures.drawMs
        << " hand_cm " << handMax.x - handMin.x << ' ' << handMax.y - handMin.y << ' ' << handMax.z - handMin.z
        << " step_ms " << measures.stepMs << " shots " << weapon.shots << " bullets " << weapon.bullets << " weapon "
        << (weapon.ready() ? weapon.name() : weaponError) << " paints " << weapon.paints() << "effects "
        << weapon.liveEffects() << " particles " << weapon.liveParticles() << " swings " << knife.swings << " knife "
        << (knife.ready() ? "ok" : knifeError) << " action " << (hand == 2 ? knife : weapon).currentAction() << " target "
        << weapon.target_[0] << ' ' << weapon.target_[1] << ' ' << weapon.target_[2] << " swaps " << measures.swaps
        << " longest_frame_ms " << measures.longestFrame << " skin " << (skinInUse[wantedWeapon].empty() ? "standard"
        : skinInUse[wantedWeapon]) << " notice " << weaponNotice << " sound " << (hasSound ? "ok" : soundError)
        << " final_voices " << sound.sounding() << " voices " << measures.maxVoices << " peak " << measures.soundPeak << " collision "
        << level.world().triangles() << " bots " << (botRenderer.isReady() ? "ok" : botsError) << " points " << bots.points()
        << " opening_ms " << measures.openingMs << " points_ms " << measures.pointsMs << " kills " << scoreboard.kills << " hits " << scoreboard.hits << " head "
        << scoreboard.head << " bot_shots " << scoreboard.shots << " against " << measures.shotsAgainst << " damage "
        << measures.damageTaken << " deaths " << deaths << " body_gun " << (botRenderer.holdsOwn() ? "skin" : "standard") << '\n';
    if(abilities){std::ofstream d(test.folder/L"ability-diagnostic.txt");d<<"agent "<<agentInUse<<" slot "<<abilities->visualSlot()<<" remote "<<abilities->remote()<<" error "<<abilitiesError<<"\n";for(size_t k=0;k<abilitySlotViews.size();k++)d<<k<<" "<<abilitySlotViews[k].diagnostic()<<"\n";for(const auto& wire:abilities->wires)d<<"wire "<<wire.id<<" from "<<wire.from.x<<" "<<wire.from.y<<" "<<wire.from.z<<" to "<<wire.to.x<<" "<<wire.to.y<<" "<<wire.to.z<<"\n";if(bots.practiceAlly)d<<"ally life "<<bots.practiceAlly->life<<" pos "<<bots.practiceAlly->j.pos.x<<" "<<bots.practiceAlly->j.pos.y<<" "<<bots.practiceAlly->j.pos.z<<"\n";for(const auto& bot:bots.list)d<<"bot suppressed "<<bot.suppressed<<" life "<<bot.life<<"\n";for(const auto& t:abilities->thrown)d<<"device "<<t.id<<" "<<t.slot<<" "<<t.pos.x<<" "<<t.pos.y<<" "<<t.pos.z<<" "<<t.worldAnim<<"\n";}
    ui.quit = true;
}

#include "app/test_multi_agent.inc"
