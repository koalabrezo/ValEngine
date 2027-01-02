// Included by test_run.cpp. Only called when --test and VAL_ACTION=multi-agent-visual.
// No OS input, no game file changes, no map reload between agents.
void App::testMultiAgentInput() {
    if (!test.on || test.action != "multi-agent-visual") return;
    auto& a = multiAgentAudit;
    const auto log = [&](const std::string& line) {
        std::ofstream(test.folder / L"multi-agent-progress.txt",std::ios::app)<<line<<'\n';
    };
    if(!a.initialized) {
        a.initialized=true;
        test.time=1e9;test.limit=std::max(test.limit,1800.0); // explicit final quit; hard real-time testFinish limit still applies
        if(level.isMenu||drill||deathmatch()||editor||rhythm||!hasWeapons||!level.hasMap||test.menu||test.shop){
            log("ERROR requires a regular map in offline free-practice, without menus/drill/deathmatch/editor");
            test.time=0;return;
        }
        char names[8192]{};size_t count=0;getenv_s(&count,names,"VAL_AGENT_SEQUENCE");
        std::istringstream requested{std::string(names)};
        for(std::string name;requested>>name;){
            const auto it=std::find_if(agents.begin(),agents.end(),[&](const Agent& ag){return ag.file==name||ag.name==name;});
            if(it==agents.end()){log("UNKNOWN "+name);continue;}
            if(std::find(a.agents.begin(),a.agents.end(),it->file)==a.agents.end())a.agents.push_back(it->file);
        }
        if(!count||!names[0])for(const auto& ag:agents)a.agents.push_back(ag.file);
        if(a.agents.empty()){log("ERROR no known agents; make sure staged hands data exists");test.time=0;return;}
        // Dummy key is never pressed; this enables the existing testFires/handsButtons branch.
        test.keys={{VK_F24,1e8f,1e8f}};test.strip.clear();test.sequence.clear();test.move={};
        test.hasCamera=false;test.botAway=0;test.dieAt=0;test.hasPosition=false;
        settings.invulnerable=1;settings.endlessAbilities=0;settings.botsShoot=0;
        hands=true;a.phase=0;a.phaseAt=elapsed();a.wallAt=now();
        log("BEGIN "+std::to_string(a.agents.size())+" agents");
    }
    if(a.finished)return;
    valid=held=clicked={}; // visual test drives logical inputs, never actual OS arrows/mouse/keyboard
    if(a.index>=a.agents.size()){
        a.finished=true;log("DONE captures "+std::to_string(a.captures)+" failed "+std::to_string(a.failed));
        test.time=0;return;
    }
    const std::string& name=a.agents[a.index];
    if(a.phase==0){
        if(isoDomain)restoreIsoDomain(false,false,true);
        if(handsLoad.valid()||readingAbilities){if(now()-a.wallAt>90){log("ERROR lingering loader");a.finished=true;test.time=0;}return;}
        if(agentInUse!=name)useHands(name);
        a.phase=1;a.phaseAt=elapsed();a.wallAt=now();log("LOAD "+name);
        return;
    }
    if(a.phase==1){
        if(agentInUse!=name||handsLoad.valid()||readingAbilities||!weapon.ready()||!gameHud.art.ready()||abilitiesOf!=name||!usesAbilities()){
            if(now()-a.wallAt>45){log("ERROR "+name+" readiness timeout "+abilitiesError);++a.failed;++a.index;a.slot=0;a.phase=0;}
            return;
        }
        if(abilities->slotAssets()){
            const auto i=size_t(a.slot);
            if(abilitySlotFailed[i]){log("ERROR "+name+" slot "+std::to_string(a.slot)+" archive unavailable: "+abilitiesError);++a.failed;if(++a.slot>=kAbilities){++a.index;a.slot=0;a.phase=0;}return;}
            else if(!abilitySlotViews[i].isReady()){
                if(now()-a.wallAt>45){log("ERROR "+name+" slot wait timed out");++a.failed;if(++a.slot>=kAbilities){++a.index;a.slot=0;a.phase=0;}return;}
                else return;
            }
        }else if(abilities->file()[0]&&!abilityView.isReady()){
            if(now()-a.wallAt>45||!abilitiesError.empty()){log("ERROR "+name+" legacy archive missing "+abilitiesError);++a.failed;++a.index;a.slot=0;a.phase=0;}return;
        }
        if(a.slot>=kAbilities){++a.index;a.slot=0;a.phase=0;return;}
        // New independent gameplay kit plus the cached native views, same map/safe start.
        if(isoDomain)restoreIsoDomain(false,false,true);
        abilityView.quiet(hasSound?&sound:nullptr);
        for(auto& v:abilitySlotViews)v.quiet(hasSound?&sound:nullptr);
        if(abilityTook){(hand==2?knife:weapon).unholster();abilityTook=false;}
        abilities=kitOf(agentInUse);abilityClicks={};abilityMapOpen=false;
        level.veils().clear();level.veilWalls().clear();
        level.mutableWorld().solidWalls.clear();level.mutableWorld().slowFields.clear();
        level.mutableWorld().bulletShields.clear();level.mutableWorld().bulletBarriers.clear();
        respawn();hand=previousHand=0;weapon.unholster();triggerReleased=true;
        if(abilities)abilities->ultimate.now=abilities->ultimate.most;
        life=kFullLife;alive=true;player.vel={};previousPlayer=shown=player;
        a.phase=2;a.phaseAt=elapsed();a.wallAt=now();a.frame=0;a.sentSlot=false;a.wasFire=false;a.wasAlt=false;
        log("SLOT "+name+" "+std::string(1,"CQEX"[a.slot]));
        return;
    }
    const double t=elapsed()-a.phaseAt;
    // One click selects ability, hold/release fire supports both immediate and charge/release casting.
    const size_t select=size_t(ActAbilityC)+a.slot;
    if(t>=.12&&!a.sentSlot){held[select]=valid[select]=clicked[select]=true;a.sentSlot=true;}
    // If key selection is itself the cast (Jett updraft etc.), do not shoot gun unnecessarily.
    const bool fire=t>=1.12&&t<1.72&&usesAbilities()&&(abilities->takesHands()||abilities->blocksWeapons()||abilities->mapTargeting()||a.wasFire);
    held[ActFire]=valid[ActFire]=fire;clicked[ActFire]=fire&&!a.wasFire;
    a.wasFire=fire;
    // Map targeting UIs that need a confirm after choosing a location: release, then click alt only if still active.
    if(t>=1.9&&t<2.05&&usesAbilities()&&abilities->mapTargeting()){
        held[ActAim]=valid[ActAim]=true;clicked[ActAim]=!a.wasAlt;a.wasAlt=true;
    }else a.wasAlt=false;
}
void App::testMultiAgentCapture() {
    if(!test.on||test.action!="multi-agent-visual")return;
    auto& a=multiAgentAudit;
    if(a.phase!=2||a.finished||a.index>=a.agents.size())return;
    // Three equip/preview + three cast/postcast captures. Wait for render and use actual simulation clock.
    static constexpr double stamps[]={.30,.65,1.08,1.35,1.87,2.65};
    static constexpr const char* labels[]={"equip-early","equip-mid","preview","cast-hold","cast-release","cast-follow"};
    if(a.frame>=std::size(stamps)||elapsed()-a.phaseAt<stamps[a.frame])return;
    auto folder=test.folder / a.agents[a.index] / std::string(1,"CQEX"[a.slot]);
    std::error_code ec;std::filesystem::create_directories(folder,ec);
    if(ec){++a.failed;}else{
        const std::string label=labels[a.frame];
        if(renderer.saveBmp((folder/(label+".bmp")).wstring()))++a.captures;else ++a.failed;
        std::ofstream d(folder/"diagnostic.txt",std::ios::app);
        d<<label<<" elapsed "<<elapsed()-a.phaseAt<<" agent "<<agentInUse<<" slot "<<(abilities?abilities->visualSlot():-1)
         <<" remote "<<(abilities&&abilities->remote())<<" held "<<(abilities&&abilities->takesHands())<<" map "<<(abilities&&abilities->mapTargeting())
         <<" error "<<abilitiesError<<" life "<<life<<" pos "<<player.pos.x<<' '<<player.pos.y<<' '<<player.pos.z<<'\n';
        if(abilities&&abilities->slotAssets())for(size_t i=0;i<abilitySlotViews.size();++i)d<<i<<' '<<abilitySlotViews[i].diagnostic()<<'\n';
        else d<<abilityView.diagnostic()<<'\n';
        if(abilities)for(const auto& t:abilities->thrown)d<<"device "<<t.id<<' '<<t.slot<<' '<<t.pos.x<<' '<<t.pos.y<<' '<<t.pos.z<<' '<<t.worldAnim<<'\n';
        for(const auto& bot:bots.list)d<<"bot "<<bot.life<<" suppressed "<<bot.suppressed<<'\n';
    }
    if(++a.frame>=std::size(stamps)){
        ++a.slot;a.frame=0;a.phase=1;a.wallAt=now();a.wasAlt=false;
        if(a.slot>=kAbilities){++a.index;a.slot=0;a.phase=0;}
    }
}


