// App glue for the visual custom 1v1 editor. Gameplay remains in CustomDuel, not here.
#include "app/app.h"
#include "game/ui/language.h"
#include "game/modes/ranks.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <utility>
#include <windows.h>

bool App::canEditCustomDuel() const {return level.hasMap&&!level.isBackdrop&&!level.isMenu&&!rhythm&&!editor&&!isoDomain;}
void App::goCustomDuel(const std::wstring& map){
    if(map==level.name&&canEditCustomDuel()){openCustomDuelEditor(true);return;}
    program.duelEditOnOpen=true;go(map);
}
void App::openCustomDuelEditor(bool fly){
    if(!canEditCustomDuel())return;
    if(!duelEditor.editing()){
        const DuelConfig* initial=customDuelConfig();if(!initial){const auto saved=program.duelDrafts.find(level.name);if(saved!=program.duelDrafts.end())initial=&saved->second;}
        // Use the actual body rather than a remote utility, death camera, zoom or shadow view.
        Vec3 eye=player.pos+Vec3{0,0,std::max(170.f,player.eye)};
        duelEditor.open(initial,eye,yaw,pitch,player.pos,level.world(),level.map.fallZones);
        if(duelEditor.config().botRank<0)duelEditor.config().botRank=std::clamp(int(settings.botsRank),0,int(kRanks.size())-1);
    }
    duelEditor.release(); ui.shopOpen=false; roundChoiceOpen=false; jumpRequested=false;page=MatchPage;ui.menuOpen=!fly;
}
void App::discardCustomDuelEditor(){duelEditor.close();ui.shopOpen=false;ui.menuOpen=false;jumpRequested=false;}
bool App::applyCustomDuelEditor(){
    if(!duelEditor.editing()||!duelEditor.ready()){duelEditor.refuse(tr("Choose both positions first."));return false;}
    const DuelConfig copy=duelEditor.config();if(auto error=validateDuelConfig(copy,level.world(),level.map.fallZones);!error.empty()){duelEditor.refuse(std::move(error));return false;}
    if(!beginCustomDuel(copy)){duelEditor.refuse(tr("The duel could not start. Check both positions and try again."));return false;}
    program.duelDrafts[level.name]=*customDuelConfig();
    if(const auto* mode=dynamic_cast<const CustomDuel*>(drill.get());mode&&mode->invalidSpawnPointCount())chat.say(ChatLog::Channel::Match,std::string(tr("Invalid points skipped: "))+std::to_string(mode->invalidSpawnPointCount()),time);
    duelEditor.close();ui.shopOpen=false;ui.menuOpen=false;jumpRequested=false;return true;
}
bool App::swapCustomDuelSpawns(){
    if(const auto* live=customDuelConfig()){
        DuelConfig next=*live;std::swap(next.playerStart,next.botStart);std::swap(next.playerYaw,next.botYaw);
        if(beginCustomDuel(next)){program.duelDrafts[level.name]=*customDuelConfig();return true;}
    }
    return false;
}
void App::customDuelEditorFrame(){
    const float g=degreesPerCount(settings.sens,1,1)*.0174532925f;CustomDuelEditor::Input in;
    in.dt=dt;in.yawDelta=mouseX*g;in.pitchDelta=-mouseY*g;in.forward=float(valid[ActForward])-float(valid[ActBack]);in.side=float(valid[ActRight])-float(valid[ActLeft]);in.up=float(valid[ActJump])-float(valid[ActCrouch]);in.fast=valid[ActWalk];
    // Existing keybinds are interpreted as editor commands only while this editor is active.
    in.place=valid[ActFire];in.orient=valid[ActAim];in.switchPoint=valid[ActUse];in.swap=valid[ActReload]||valid[ActSwapDuelSpawns];in.apply=pressed[VK_RETURN];in.circleMode=clicked[ActDuelCircle];in.pointsMode=clicked[ActDuelAddPoints];in.deletePoint=clicked[ActDuelDeletePoint];in.radiusStep=int(pressed[kWheelUp])-int(pressed[kWheelDown]);
    if(duelEditor.update(in,level.world(),level.map.fallZones))applyCustomDuelEditor();
}
void App::drawCustomDuelEditorHud(){
    if(!gameHud.art.ready())return;gameHud.begin(ImGui::GetIO().DisplaySize,time);const auto key=[&](Action a){return settings.keys.first(a);};
    duelEditor.draw(gameHud,camera,renderer.aspect(),{key(ActFire),key(ActAim),key(ActSwapDuelSpawns)?key(ActSwapDuelSpawns):key(ActReload),key(ActUse),key(ActWalk),key(ActJump),key(ActCrouch),key(ActDuelCircle),key(ActDuelAddPoints),key(ActDuelDeletePoint)},mapProjection(textOf(level.name)));
}
void App::customDuelPage(){
    const bool editing=duelEditor.editing();const DuelConfig* live=customDuelConfig();
    kit.sideTitle(editing?tr("EDITING"):tr("PLAYING"),tr("CUSTOM 1V1"));
    if(editing){
        if(kit.side(tr("PLACE IN 3D"),MenuKit::Look::Main)){duelEditor.release();ui.menuOpen=false;return;}
        if(kit.side(live?tr("APPLY AND RESTART ROUND"):tr("START DUEL"),MenuKit::Look::Green,duelEditor.ready())){applyCustomDuelEditor();return;}
        if(kit.side(tr("DISCARD CHANGES"))){discardCustomDuelEditor();return;}
    }else if(live){
        if(kit.side(tr("EDIT SPAWNS"),MenuKit::Look::Green)){openCustomDuelEditor(false);return;}
        if(kit.side(tr("EDIT BOT SPAWN AREA"))){openCustomDuelEditor(false);duelEditor.select(CustomDuelEditor::Point::Bot);return;}
        if(kit.side(tr("SWAP SPAWNS"))){swapCustomDuelSpawns();return;}
        if(kit.side(tr("RESTART DUEL"))){const auto config=*live;beginCustomDuel(config);ui.menuOpen=false;return;}
        if(kit.side(tr("LEAVE DUEL"))){endCustomDuel();ui.menuOpen=false;return;}
    }
    if(kit.side(tr("CHANGE MAP / MODE"))){if(live)endCustomDuel();duelEditor.close();go(L"Menu");return;}
    auto& art=kit.art;const float left=kit.listLeft(),wide=kit.listWide(),right=left+wide;
    constexpr float top=180;const float column=std::max(310.f,wide*.53f-15),other=wide-column-20;
    const MapProjection* projection=mapProjection(textOf(level.name));const bool showMap=editing&&projection&&other>=230&&art.find("minimap:"+std::string(projection->name));
    const float controls=showMap?column:wide;
    const DuelConfig& config=editing?duelEditor.config():*live;
    kit.beginPanel("duel configuration",{left,top},{controls,670});
    kit.section(tr("DUEL RULES"));
    bool skills=config.skillsEnabled;
    if(kit.onOff(tr("Agent abilities"),skills,tr("Off blocks agent abilities only in this duel. Changing the setting restarts the duel and resets the score."))){
        if(editing)duelEditor.config().skillsEnabled=skills;
        else if(live){DuelConfig next=*live;next.skillsEnabled=skills;if(beginCustomDuel(next))program.duelDrafts[level.name]=*customDuelConfig();kit.endList();return;}
    }
    std::vector<std::string> ranks;for(const RankSkill& r:kRanks)ranks.push_back(tr(r.name));
    int rank=std::clamp(config.botRank<0?int(settings.botsRank):config.botRank,0,int(kRanks.size())-1);
    if(kit.dropdown(tr("Difficulty"),rank,ranks)){
        if(editing)duelEditor.config().botRank=rank;
        else if(live){DuelConfig next=*live;next.botRank=rank;if(beginCustomDuel(next))program.duelDrafts[level.name]=*customDuelConfig();kit.endList();return;}
    }
    bool moving=config.botMoves;
    if(kit.onOff(tr("Bot movement"),moving)){
        if(editing)duelEditor.config().botMoves=moving;
        else if(live){DuelConfig next=*live;next.botMoves=moving;if(beginCustomDuel(next))program.duelDrafts[level.name]=*customDuelConfig();kit.endList();return;}
    }
    kit.note(tr("Bot movement off: the bot stays at its spawn, but still aims and shoots."));
    const auto spawnMode=effectiveBotSpawnMode(config);
    int mode=spawnMode==DuelBotSpawnMode::Circle?1:spawnMode==DuelBotSpawnMode::Points?2:0;
    if(kit.dropdown(tr("Spawn mode"),mode,{tr("Fixed"),tr("Circle"),tr("Custom points")})){
        if(!editing)openCustomDuelEditor(false);
        duelEditor.setSpawnMode(mode==1?DuelBotSpawnMode::Circle:mode==2?DuelBotSpawnMode::Points:DuelBotSpawnMode::Fixed);
        if(!editing){kit.endList();return;}
    }
    if(effectiveBotSpawnMode(config)==DuelBotSpawnMode::Circle){
    int radiusMeters=std::clamp(int(std::lround(config.botSpawnRadius/100.f)),1,20);
    if(kit.slider(tr("Bot spawn radius"),radiusMeters,1,20,nullptr,nullptr," m")){
        if(!editing){openCustomDuelEditor(false);duelEditor.select(CustomDuelEditor::Point::Bot);}
        duelEditor.config().botSpawnRadius=float(radiusMeters)*100.f;
        if(!editing){kit.endList();return;}
    }
    kit.note(tr("Each round selects a valid point within this radius."));
    if(!editing&&config.botSpawnRadius>0)if(const auto* mode=dynamic_cast<const CustomDuel*>(drill.get())){
        if(mode->spawnCandidateCount()==0)kit.note(tr("No alternative valid spawn in this area. Using the exact center."));
        else kit.note(std::string(tr("Valid alternate spawns: "))+std::to_string(mode->spawnCandidateCount()));
    }
    }else if(effectiveBotSpawnMode(config)==DuelBotSpawnMode::Points){
        kit.note(std::string(tr("Manual bot points: "))+std::to_string(1+config.botSpawnPoints.size()));
        if(!editing)if(const auto* mode=dynamic_cast<const CustomDuel*>(drill.get())){kit.note(std::string(tr("Valid points: "))+std::to_string(mode->spawnCandidateCount()));if(mode->invalidSpawnPointCount())kit.note(std::string(tr("Invalid points skipped: "))+std::to_string(mode->invalidSpawnPointCount()));}
    }
    kit.note(std::string(tr("Agent: "))+agentName());
    kit.note(tr("Use Collection to choose the player agent. The existing bot weapon preferences are retained."));
    kit.section(tr("SPAWN POSITIONS"));
    kit.note(std::string(tr("Swap shortcut: "))+keyName(settings.keys.first(ActSwapDuelSpawns))+" | "+tr("Controls > Interface"));
    if(editing){
        int which=duelEditor.selected()==CustomDuelEditor::Point::Player?0:duelEditor.extraSelected()?2+duelEditor.selectedExtra():1;
        std::vector<std::string> positions{tr("Player"),tr("Primary bot point")};
        if(effectiveBotSpawnMode(config)==DuelBotSpawnMode::Points)for(size_t i=0;i<config.botSpawnPoints.size();++i)positions.push_back("B"+std::to_string(i+2));
        if(kit.dropdown(tr("Edit position"),which,positions)){if(which<2)duelEditor.select(which==0?CustomDuelEditor::Point::Player:CustomDuelEditor::Point::Bot);else duelEditor.selectExtra(size_t(which-2));}
        if(effectiveBotSpawnMode(config)==DuelBotSpawnMode::Points){
            const int pointAction=kit.buttons({duelEditor.addingPoints()?tr("STOP ADDING"):tr("ADD BOT POINTS"),tr("REMOVE BOT POINT")},{},(duelEditor.ready()?0u:1u)|(duelEditor.extraSelected()?0u:2u));
            if(pointAction==0){if(duelEditor.addingPoints())duelEditor.stopAdding();else duelEditor.beginAddPoints();}else if(pointAction==1)duelEditor.removeSelectedExtra();
            kit.note(duelEditor.addingPoints()?tr("Each valid click adds another point. Select a listed point to move or remove it."):tr("Choose a listed point to edit it, or add as many alternatives as you want."));
            if(duelEditor.extraSelected())kit.note(duelEditor.extraDescription(size_t(duelEditor.selectedExtra())));
        }
        kit.note(std::string(tr("Player"))+": "+duelEditor.description(CustomDuelEditor::Point::Player));
        kit.note(std::string(tr("Enemy bot"))+": "+duelEditor.description(CustomDuelEditor::Point::Bot));
        float degrees=duelEditor.selectedYaw()*57.2957795f;
        kit.enabled(duelEditor.extraSelected()||(duelEditor.has(duelEditor.selected())&&!duelEditor.addingPoints()));if(kit.slider(tr("Facing angle"),degrees,-180,180,0,tr("In 3D, look in the desired direction and use alternate fire.")))duelEditor.selectedYaw(degrees*.0174532925f);kit.enabled(true);
        const int action=kit.buttons({tr("SWAP SPAWNS"),duelEditor.extraSelected()?tr("REMOVE BOT POINT"):tr("CLEAR SELECTED"),tr("FACE EACH OTHER")},{},(duelEditor.ready()?0u:5u)|(duelEditor.has(duelEditor.selected())?0u:2u));
        if(action==0)duelEditor.swapPoints();else if(action==1)duelEditor.clearSelected();else if(action==2)duelEditor.faceBoth();
        kit.note(tr("In 3D, fly to any height and place the spawn on the top of a valid floor. Points are changed without reloading the map."));
        if(!duelEditor.error().empty())kit.note(std::string(tr("Position: "))+duelEditor.error());
    }else{
        const auto pos=[](Vec3 p){char text[96];std::snprintf(text,sizeof text,"X %.1f   Y %.1f   Z %.1f m",p.x/100.f,p.y/100.f,p.z/100.f);return std::string(text);};
        kit.note(std::string(tr("Player"))+": "+pos(config.playerStart));kit.note(std::string(tr("Enemy bot"))+": "+pos(config.botStart));
        kit.note(tr("Press Esc to edit locations, abilities, difficulty or movement. Applying changes starts a new duel with a reset score and the current map stays loaded."));
    }
    kit.endList();
    if(showMap){
        const float size=std::min(other,490.f);const ImVec2 at{right-size,top+24};
        art.text(HudArt::Medium,15,{at.x,top},tr("PLACE ON MAP"),MenuKit::cream());duelEditor.drawMap(art,*projection,at,size,true);kit.border(at,{size,size},MenuKit::cream(.25f));
        if(kit.zone("duel map placement",at,{size,size})){const ImVec2 cursor=ImGui::GetIO().MousePos;MapPoint uv{(cursor.x/art.unit()-at.x)/size,(cursor.y/art.unit()-at.y)/size};duelEditor.pickMap(uv,*projection,level.world(),level.map.fallZones);}
        float y=at.y+size+10;
        const auto& floors=duelEditor.mapCandidates();if(!floors.empty()){
            std::vector<std::string> choices;choices.reserve(floors.size());for(Vec3 p:floors){char text[64];std::snprintf(text,sizeof text,"Z %.1f m",p.z/100.f);choices.emplace_back(text);}
            int chosen=duelEditor.mapChoice();if(kit.choice("duel floor",{at.x,y},{size,42},chosen,choices))duelEditor.mapChoice(chosen);
            y+=50;if(kit.button(tr("USE SELECTED FLOOR"),{at.x,y},{size,44},MenuKit::Look::Green)){duelEditor.applyMap(level.world(),level.map.fallZones);}y+=52;
        }
        kit.paragraph(HudArt::Regular,11,{at.x,y},size,tr("Click any visible map point, then choose the exact height. Several floors can share the same map coordinates."),MenuKit::cream(.85f));
    }
}
void App::drawCustomDuelIndicator(){if(const auto* config=customDuelConfig()){auto& a=gameHud.art;const float x=a.width()*.5f;a.centered(HudArt::Regular,10,{x,125},config->skillsEnabled?tr("CUSTOM 1V1 | ABILITIES ON"):tr("CUSTOM 1V1 | ABILITIES OFF"),MenuKit::cream(.85f));}}



