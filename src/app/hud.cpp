#include "game/abilities/kayo.h"
// What is drawn over the image while playing: crosshair, HUD of the game, bots' hitboxes and scoreboard. The look is in hud_style.h.
#include "app/app.h"
#include "app/crosshair_view.h"
#include "app/hud_style.h"
#include <algorithm>
#include <cmath>
#include <cfloat>
#include <cstdio>

namespace {
    ImVec2 screenSize() { return ImGui::GetIO().DisplaySize; }
}

void App::drawHud() {
    weapon.tracers = settings.tracers > 0;
    weapon.leftHanded = knife.leftHanded = settings.leftHanded > 0;
    weapon.noScopeDot = weapon.ready() && slotOf(weapon.name()) == 0
        && std::string(findWeapon(weapon.name())->category) == "Sniper Rifles";
    if (editor) {
        if (!ui.menuOpen && gameHud.art.ready()) {
            gameHud.begin(screenSize(), time);
            const auto key = [&](Action a) { return settings.keys.first(a); };
            editor->draw(gameHud, viewCamera(), renderer.aspect(), {key(ActRestart), key(ActWalk), key(ActJump), key(ActCrouch)});
        }
        return;
    }
    if (settings.showCrosshair > 0 && !bots.fallen && !(usesAbilities()&&abilities->slotAssets()&&(abilities->remote()||abilities->mapTargeting()||abilities->shadowTargeting()||(agentInUse=="Deadeye"&&abilities->visualSlot()==AbilityX&&abilities->abilityZoom()>1)))) hudCrosshair();
    if (!ui.menuOpen && !ui.shopOpen && !rhythm && alive && botsActive()) hudBotReveal();
    if (settings.showHud <= 0) {
        if (gameHud.art.ready()) {
            gameHud.begin(screenSize(), time);
            hudChat();
        }
        return;
    }
    if (rhythm) rhythm->drawHud(dpi);
    if (gameHud.art.ready()) {
        gameHud.begin(screenSize(), time);
        if (const float dark = darkness(); dark > 0) gameHud.art.rect({0, 0}, {gameHud.art.width(), 1080}, {0, 0, 0, dark});
        if(alive&&usesAbilities()&&agentInUse=="Deadeye"&&abilities->visualSlot()==AbilityX&&abilities->abilityZoom()>1)gameHud.drawChamberScope(abilities->abilityZoom());
        if (!rhythm) hudGame();
        hudTop();
        gameHud.drawVersion(options.version);
        hudChat();
        if (valid[ActScoreboard]) hudBoard();
        if(!ui.menuOpen&&!ui.shopOpen&&alive&&usesAbilities()&&abilities->mapTargeting())hudAbilityMap();
        if(alive&&usesAbilities()&&(agentInUse=="Wraith"||agentInUse=="Mage")&&abilities->slots[AbilityE].held)gameHud.drawShadowToggle(settings.keys.first(ActReload));
        if(alive&&usesAbilities()&&abilities->flashRemaining()>0)gameHud.drawPhoenixFlash(abilities->flashRemaining());
        if(alive&&usesAbilities()&&agentInUse=="Vampire"){
            // Widget_Vampire_OrbTimer: 100 x 15 black backdrop, pink actual remaining fraction.
            float matrix[16];cameraMatrix(viewCamera(),renderer.aspect(),matrix);
            for(const auto& orb:abilities->markers){
                if(orb.kind!=PracticeMarker::Orb||!level.world().sees(camera.eye,orb.pos))continue;
                const Vec3 p=orb.pos+Vec3{0,0,70};const float depth=matrix[12]*p.x+matrix[13]*p.y+matrix[14]*p.z+matrix[15];
                if(depth<=10)continue;
                const float x=(matrix[0]*p.x+matrix[1]*p.y+matrix[2]*p.z+matrix[3])/depth,y=-(matrix[4]*p.x+matrix[5]*p.y+matrix[6]*p.z+matrix[7])/depth;
                if(std::abs(x)>1||std::abs(y)>1)continue;
                const float width=100*std::clamp(550.f/depth,.35f,1.f),height=width*.15f;
                const ImVec2 at{(1+x)*gameHud.art.width()*.5f-width*.5f,(1+y)*540-height*.5f};
                gameHud.art.rect(at,{width,height},{0,0,0,1});
                gameHud.art.rect(at,{width*std::clamp(orb.left/3.f,0.f,1.f),height},{1,.071f,.9953f,1});
            }
        }
    }
    if (botsActive() && settings.botsHitboxes > 0) hudHitboxes();
    if (settings.showHud > 0 && settings.showInfo > 0) hudInfo();
}

// How narrow what is drawn on the screen has to be, to have the shape of the world when the window stretches it.
float App::squeeze() const { return renderer.screenWidth() / renderer.screenHeight() / renderer.aspect(); }

void App::hudCrosshair() {
    ImDrawList* dl = ImGui::GetBackgroundDrawList();
    const ImVec2 screen = screenSize();
    const Crosshair& profile = settings.crosshair();
    const float px = screen.y * .5f / (std::tan(camera.fovH * .00872664626f) * 9 / 16);  // as in cameraMatrix
    const auto pixels = [&](float degrees) { return std::tan(degrees * .0174532925f) * px; };
    ImVec2 center{screen.x / 2, screen.y / 2};
    if (!weaponInHand()) {
        drawCrosshair(dl, profile.layerFor(false), center, 0, 0, 0, 1, false);
        return;
    }
    const bool aiming = weapon.aiming() > .5f;
    if (weapon.hasScope() && aiming) {
        const ScopeCrosshair& l = profile.scope;
        // The game's dot material (Sniper_Dot_MAT) is off with any spread at all: it only shows when the shot goes dead straight.
        const Weapon::AimError now = weapon.aimError();
        if (weapon.scope() && weapon.noScopeDot && l.point && l.size > 0 && now.shot + now.movement < 1e-3f) drawScopeDot(dl, l, center, screen.y);
        return;
    }
    const Weapon::AimError e = weapon.aimError();
    const std::string& name = weapon.name();
    const Deviation q = weapon.beyondCamera();
    center.x += pixels(q.lateral) * squeeze();
    center.y -= pixels(q.vertical);
    drawCrosshair(dl, profile.layerFor(aiming), center, pixels(openness(weaponJump(name), e.shot, e.sinceShot, e.fireRate)),
        pixels(e.movement), pixels(e.minimum), profile.fadeOnShot ? weapon.crosshairOpacity() : 1,
        roundCrosshair(name) && !profile.primaryForAll);
}

std::string App::nameOf(const std::string& file) const {
    for (const Agent& a : agents)
        if (a.file == file) return a.name;
    return file;
}

GameHud::Fighter App::fighter(int agent) const {
    if (agent < 0) return {"Me", agentInUse, true};
    const AgentBody* a = botRenderer.agents.at(agent);
    return a ? GameHud::Fighter{nameOf(a->file), a->file} : GameHud::Fighter{"Bot", ""};
}

std::pair<float, float> App::lifeAndArmor() const {
    // armor absorbs 66% of the damage until its 50 points run out
    const float suffered = kFullLife - std::max(life,0.f)+abilityHealed, absorbed=std::clamp(suffered*.66f,0.f,50.f);
    const float armor=50-absorbed;return {std::clamp(life-armor,0.f,100.f),armor};
}

// Where nobody is hurt, the life stays full.
void App::hudGame() {
    const Vec3 eye = camera.eye;
    gameHud.drawDamage(eye, yaw);
    gameHud.drawWeak(alive && lifeAndArmor().first < GameHud::kWeak);
    if (alive) gameHud.drawDanger(eye, yaw, 2 / .0174532925f * std::atan(std::tan(camera.fovH * .00872664626f) * 9 / 16 * renderer.aspect()));
    const auto [health, armor] = lifeAndArmor();
    if (alive) gameHud.drawLife(health, armor, 50);
    if (weaponInHand() && alive && !mode->endlessMagazine(settings))
        gameHud.drawAmmo(weapon.name(), weapon.bullets, weapon.num().magazine, weapon.reserve, weapon.reloading(), mode->endlessReserve(settings));
    if (alive) hudAbilities();
    if(alive&&usesAbilities()&&agentInUse=="Grenadier"){
        std::vector<std::string> suppressed;for(const auto& b:bots.list)if(b.alive&&b.suppressionNotice>0)if(const auto* a=botRenderer.agents.at(b.agent))suppressed.push_back(a->file);
        gameHud.drawKayoSuppression(suppressed);if(const auto* k=dynamic_cast<const Kayo*>(abilities.get());k&&k->downed())gameHud.drawKayoDowned(k->downSeconds(),k->rebootProgress());
    }
    if(alive&&usesAbilities()&&abilities->slotAssets()&&abilities->remote()){
        if(agentInUse=="Gumshoe")gameHud.drawCypherCamera();else if(agentInUse!="Guide"&&agentInUse!="AggroBot"){const auto t=abilities->timer;gameHud.drawSovaDrone(t.whole>0?t.left/t.whole:0,abilities->remoteDart(),abilities->remoteHealth());}
    }else if(alive&&usesAbilities()&&abilities->bowCharge()>=0)gameHud.drawSovaBow(abilities->bowCharge(),abilities->bowBounces(),settings.keys.first(ActAim));
    else if (alive && usesAbilities() && abilities->practiceKit()&&!abilities->slotAssets()) hudPracticeEffects();
    if (alive && abilityInHand() && (!abilities->practiceKit()||agentInUse=="Deadeye") && abilities->ammo >= 0) gameHud.drawAmmo(agentInUse=="Deadeye"?(abilities->visualSlot()==AbilityQ?"Chamber:Q":"Chamber:X"):"Jett:X", abilities->ammo, abilities->magazine, -1, false);
    std::array<GameHud::Item, 3> items;
    const auto capitals = [](std::string t) {
        for (char& c : t) c = char(std::toupper(static_cast<unsigned char>(c)));
        return t;
    };
    for (size_t k = 0; k < items.size(); k++) {
        const std::string name = k < 2 ? loadout[k] : kKnife;
        const Skin* skin = skinInUse[name].empty() ? nullptr : findSkin(name, skinInUse[name]);
        items[k] = {name, k < 2 ? capitals(name) : "MELEE", skin ? capitals(skin->name) : "", keyName(settings.keys.first(Action(ActPrimary + k)))};
    }
    gameHud.drawInventory(items, hand);
    if (parts.count()) hudUse();
    hudSpike();
    gameHud.drawKills();
}

bool App::revealBots() {
    if (!alive || editor || rhythm || !botsActive() || time - botsRevealedAt < .60
        || std::none_of(bots.list.begin(), bots.list.end(), [](const Bot& bot) { return bot.alive; })) return false;
    botsRevealedAt = time;
    constexpr size_t cue = HudArt::MenuClick - HudArt::MenuHover;
    if (cue < program.menuSounds.size()) {
        program.menuSound.play(program.menuSounds[cue], 0.f, false, .23f);
        if (test.on && test.action == "revealcheck") cuesSaid += "reveal-cue ";
    }
    return true;
}

void App::hudBotReveal() {
    const double age = time - botsRevealedAt;
    const bool cheat = botsRevealedAt >= 0 && age < .56 && !(age >= .18 && age < .38);
    if (!cheat && std::none_of(bots.list.begin(),bots.list.end(),[](const Bot& b){return b.alive&&b.revealed>0;})) return;
    ImDrawList* draw = ImGui::GetBackgroundDrawList();
    const ImVec2 screen = screenSize();
    const float size = std::clamp(screen.y * .012f, 6.f, 16.f);
    float matrix[16];
    cameraMatrix(viewCamera(), renderer.aspect(), matrix);
    for (const Bot& bot : bots.list) {
        if (!bot.alive || (!cheat && bot.revealed <= 0)) continue;
        const Vec3 pos = bot.j.pos + Vec3{0, 0, 104};
        const float depth = matrix[12] * pos.x + matrix[13] * pos.y + matrix[14] * pos.z + matrix[15];
        const float divisor = std::max(std::abs(depth), 1.f);
        float x = (matrix[0] * pos.x + matrix[1] * pos.y + matrix[2] * pos.z + matrix[3]) / divisor;
        float y = -(matrix[4] * pos.x + matrix[5] * pos.y + matrix[6] * pos.z + matrix[7]) / divisor;
        const float edge = std::max(std::abs(x), std::abs(y));
        if (depth < 10.f || edge > .91f) {
            if (edge < .001f) y = .91f;
            else x *= .91f / edge, y *= .91f / edge;
        }
        const ImVec2 at{(1 + x) * screen.x * .5f, (1 + y) * screen.y * .5f};
        draw->AddCircle(at, size, IM_COL32(15, 21, 25, 225), 24, 4.5f);
        draw->AddCircle(at, size, bot.revealed>0?IM_COL32(255,190,55,250):IM_COL32(104,239,214,250), 24, 2.f);
        draw->AddCircleFilled(at, 2.3f, IM_COL32(216, 255, 247, 247), 10);
        if (cheat && test.on && test.action == "revealcheck") {
            const char* pulse = age < .18 ? "reveal-first " : "reveal-second ";
            if (cuesSaid.find(pulse) == std::string::npos) cuesSaid += pulse;
        }
    }
}

void App::hudPracticeEffects() {
    auto* draw=ImGui::GetBackgroundDrawList();
    const ImVec2 screen=screenSize();
    float matrix[16]; cameraMatrix(viewCamera(),renderer.aspect(),matrix);
    auto project=[&](Vec3 pos,ImVec2& at,float& depth){
        depth=matrix[12]*pos.x+matrix[13]*pos.y+matrix[14]*pos.z+matrix[15];
        if(depth<15.f)return false;
        const float x=(matrix[0]*pos.x+matrix[1]*pos.y+matrix[2]*pos.z+matrix[3])/depth;
        const float y=-(matrix[4]*pos.x+matrix[5]*pos.y+matrix[6]*pos.z+matrix[7])/depth;
        at={(1+x)*screen.x*.5f,(1+y)*screen.y*.5f};
        return std::fabs(x)<1.1f&&std::fabs(y)<1.1f;
    };
    for(const PracticeMarker& m:abilities->markers){
        ImVec2 at;float depth;
        const bool visible=project(m.pos,at,depth);
        if(m.kind==PracticeMarker::Beam){
            const float opacity=std::clamp(m.left/.36f,0.f,1.f);
            draw->AddCircle({screen.x*.5f,screen.y*.5f},screen.y*.12f,IM_COL32(65,185,255,int(160*opacity)),48,4.f);
            continue;
        }
        if(!visible || (m.kind!=PracticeMarker::Target&&!level.world().sees(camera.eye,m.pos)))continue;
        const ImU32 color=(m.kind==PracticeMarker::ArrowShock||m.kind==PracticeMarker::Shock||m.kind==PracticeMarker::Blast||m.kind==PracticeMarker::Orb||m.kind==PracticeMarker::Device)?IM_COL32(255,176,55,225):(m.kind==PracticeMarker::Target||m.kind==PracticeMarker::Shadow)?IM_COL32(165,104,255,235):IM_COL32(45,190,255,240);
        float radius=8.f;
        if(m.kind==PracticeMarker::Shock||m.kind==PracticeMarker::Recon||m.kind==PracticeMarker::Blast||m.kind==PracticeMarker::Target||m.kind==PracticeMarker::Shadow)
            radius=std::clamp(m.radius*screen.y/(2*std::max(100.f,depth)),12.f,screen.y*.42f);
        draw->AddCircle(at,radius,color,48,2.5f);
        draw->AddCircleFilled(at,3.f,color,12);
        if(m.kind==PracticeMarker::ArrowRecon||m.kind==PracticeMarker::ArrowShock||m.kind==PracticeMarker::Orb){
            ImVec2 tail;float d;if(project(m.to,tail,d))draw->AddLine(tail,at,color,2.f);
        }
    }
    if(abilities->remote()){
        draw->AddRect({screen.x*.08f,screen.y*.08f},{screen.x*.92f,screen.y*.90f},IM_COL32(44,203,193,200),0,0,2.f);
        draw->AddCircle({screen.x*.5f,screen.y*.5f},screen.y*.025f,IM_COL32(44,203,193,220),24,2.f);
    }
    const std::string hint=abilities->hint();
    if(!hint.empty()){
        const float font=std::clamp(screen.y*.020f,12.f,23.f);
        const ImVec2 size=ImGui::GetFont()->CalcTextSizeA(font,FLT_MAX,0,hint.c_str());
        const ImVec2 p{(screen.x-size.x)/2,screen.y*.69f};
        draw->AddRectFilled({p.x-8,p.y-5},{p.x+size.x+8,p.y+size.y+5},IM_COL32(12,22,36,210),4);
        draw->AddText(ImGui::GetFont(),font,p,IM_COL32(135,220,255,255),hint.c_str());
    }
}

void App::hudHitboxes() {
    ImDrawList* dl = ImGui::GetBackgroundDrawList();
    const ImVec2 screen = screenSize();
    float mv[16];
    cameraMatrix(viewCamera(), renderer.aspect(), mv);
    const float narrow = squeeze(), scale = screen.y * .5f / (std::tan(viewCamera().fovH * .00872664626f) * 9 / 16);
    auto onScreen = [&](const Vec3& p, ImVec2& s, float& w) {
        w = mv[12] * p.x + mv[13] * p.y + mv[14] * p.z + mv[15];
        if (w < 10) return false;
        s = {(1 + (mv[0] * p.x + mv[1] * p.y + mv[2] * p.z + mv[3]) / w) * screen.x / 2,
            (1 - (mv[4] * p.x + mv[5] * p.y + mv[6] * p.z + mv[7]) / w) * screen.y / 2};
        return true;
    };
    for (const Bot& b : bots.list)
        if (b.alive) {
            const auto o = bots.bones(b, drawAlpha);
            for (const auto& cx : bots.skeleton.boxes) {
                ImVec2 p, q;
                float w1, w2;
                if (!onScreen(transformPoint(cx.a, o[size_t(cx.bone)]), p, w1)
                    || !onScreen(transformPoint(cx.b, o[size_t(cx.bone)]), q, w2))
                    continue;
                const ImU32 color = cx.region == Head ? IM_COL32(255, 70, 70, 255) : cx.region == Leg
                    ? IM_COL32(90, 170, 255, 255) : IM_COL32(255, 220, 70, 255);
                const float r1 = cx.radius * scale / w1, r2 = cx.radius * scale / w2;
                dl->AddEllipse(p, {r1 * narrow, r1}, color, 0, 24);
                dl->AddEllipse(q, {r2 * narrow, r2}, color, 0, 24);
                const float dx = (q.x - p.x) / narrow, dy = q.y - p.y, n = std::sqrt(dx * dx + dy * dy);
                if (n > 1)
                    for (float s : {-1.f, 1.f})
                        dl->AddLine({p.x - dy / n * r1 * s * narrow, p.y + dx / n * r1 * s},
                            {q.x - dy / n * r2 * s * narrow, q.y + dx / n * r2 * s}, color);
            }
        }
}

// The score of each mode: kills against deaths, kills against who got to the center, or the combo against the misses.
void App::hudTop() {
    GameHud::Top top;
    if (alive) top.mine.alive = {agentInUse};
    top.life = lifeAndArmor().first / 100;
    top.clock = matchTime;
    top.now = time;
    if (usesAbilities() && alive)
        top.ultimate = abilities->ultimate.active ? GameHud::Ultimate::Active
            : abilities->ultimate.now >= abilities->ultimate.most ? GameHud::Ultimate::Ready : GameHud::Ultimate::None;
    if (rhythm) {
        const RhythmStage::Standing s = rhythm->standing();
        top.mine.score = s.combo;
        top.theirs.score = s.misses;
        top.clock = std::ceil(s.left);
    } else {
        top.mine.score = drill ? drill->number() : scoreboard.kills;
        if (drill && drill->wait() > 0) top.clock = std::ceil(drill->wait());
        top.theirs.score = deaths;
        if (botsActive())
            for (const Bot& b : bots.list)
                if (const AgentBody* a = b.alive ? botRenderer.agents.at(b.agent) : nullptr) top.theirs.alive.push_back(a->file);
    }
    if (drill) {
        if (const auto score = drill->score()) std::tie(top.mine.score, top.theirs.score) = *score;
        if (const auto left = drill->clock(); left && drill->wait() <= 0) top.clock = std::ceil(*left);
    }
    if (const Spike* s = spikeHere()) top.spike = s->state() == Spike::Planted && drill->wait() <= 0;
    // the free game of a map starts where the defenders do
    if (drill ? !drill->attacks() : level.hasMap && !level.isBackdrop) top.role = GameHud::Role::Defender;
    else if (drill) top.role = GameHud::Role::Attacker;
    gameHud.drawTop(top);
    if (!drill) return;
    if (const Drill::News news = drill->news(); !news.text.empty())
        gameHud.drawOutcome({news.text, news.with, news.good, news.since, news.left});
}

void App::hudBoard() {
    const auto percent = [](int part, int all) { return std::to_string(all ? 100 * part / all : 0) + "%"; };
    const auto text = [](int n) { return std::to_string(n); };
    GameHud::Board board{agentInUse, nameOf(agentInUse), level.name.empty() ? "" : "[ " + textOf(level.name) + " ]", alive, {}};
    const Scoreboard& s = scoreboard;
    if (rhythm) {
        const RhythmStage::Standing r = rhythm->standing();
        char accuracy[16];
        std::snprintf(accuracy, sizeof accuracy, "%.1f%%", r.accuracy * 100);
        if (!r.title.empty()) board.place = r.title;
        board.columns = {{"SCORE", 0, {text(r.score)}}, {"ACCURACY", 0, {accuracy}}, {"COMBO", 0, {text(r.combo)}},
            {"BEST", 0, {text(r.bestCombo)}}, {"PERFECT", 0, {text(r.perfects)}}, {"OK", 0, {text(r.oks)}}, {"MISS", 0, {text(r.misses)}}};
    } else if (drill) {
        board.place = drillTitle;
        board.columns = {{"KILLS", 0, {text(s.kills)}}, {"DEATHS", 0, {text(deaths)}}, {"ACCURACY", 0, {percent(s.hits, s.shots)}},
            {"HS %", 0, {percent(s.head, s.hits)}}};
        for (const auto& [name, value] : drill->columns()) board.columns.push_back({name, 0, {value}});
    } else {
        // nobody plays from afar: the ping never changes
        board.columns = {{"ULTIMATE", 144, {abilities ? text(abilities->ultimate.now) + " / " + text(abilities->ultimate.most) : "0 / 7"}}, {"KDA", 144, {text(s.kills), text(deaths), "0"}},
            {"LOADOUT", 180, {}, loadout[0].empty() ? loadout[1] : loadout[0]}, {"PING", 66, {"0"}}};
    }
    for (GameHud::Column& c : board.columns)
        if (c.width == 0) c.width = GameHud::Board::kColumns / float(board.columns.size());
    gameHud.drawBoard(board);
}

void App::hudInfo() {
    if (!gameHud.art.ready()) return;
    gameHud.art.begin(screenSize());
    const auto whole = [](float v) { return std::to_string(int(std::lround(v))); };
    const auto ms = [](double v) {
        char b[24];
        std::snprintf(b, sizeof b, "%.1fms", v);
        return std::string(b);
    };
    std::vector<std::pair<std::string, std::string>> stats{{"Client FPS", whole(averageFps)}, {"1% Low", whole(worstFps)},
        {"CPU (Game) Time", ms(cost.game)}, {"CPU (Render) Time", ms(cost.render)}, {"GPU Render Time", ms(cost.gpu)},
        {"Used Physical Memory", whole(memoryMb) + "MB"}, {"Speed", whole(horizontalSpeed(player))}};
    if (updateReady()) stats.push_back({"New version", "Esc"});
    gameHud.drawStats(stats);
}

void App::hudAbilityMap(){if(const auto* map=abilityMap()){
    if(abilities->mapRange()>0)gameHud.drawBrimMap(*map,abilityMapCursor,player.pos,abilities->mapRange(),abilities->mapCursorRadius(),abilities->mapWidgetScale(),abilities->mapMarks(),abilities->mapTargetValid());
    else gameHud.drawAbilityMap(*map,abilityMapCursor,player.pos,agentInUse,abilities->mapTargetValid());
}}
