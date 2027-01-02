// Included only in App::testSequence(); all effects are scoped to --test + VAL_ACTION.
if(test.on&&test.action=="custom-duel-runtime"){
    struct DuelRuntime {
        int stage=0,checks=0,failed=0,charges=0;
        double entered=0,opened=0;
        const World* originalWorld=nullptr;
        const Drill* round=nullptr;
        std::wstring map;
        Vec3 firstPlayer{4905.58f,-3402.21f,400.f}, firstBot{4055.58f,-4181.79f,400.f}, changedBot{};
        bool finished=false;
    };
    static DuelRuntime t;
    if(t.finished)return;
    const auto path=test.folder/L"custom-duel-runtime.tsv";
    const auto check=[&](const char* name,bool ok){
        ++t.checks;t.failed+=!ok;std::ofstream(path,std::ios::app)<<(ok?"PASS":"FAIL")<<"\t"<<name<<"\t"<<elapsed()<<"\n";
        return ok;
    };
    const auto finish=[&]{
        t.finished=true;
        std::ofstream(path,std::ios::app)<<"RESULT\t"<<(t.failed?"FAIL":"PASS")<<"\t"<<t.checks<<"\t"<<t.failed<<"\n";
        test.time=elapsed()+.2;
    };
    const auto need=[&](const char* name,bool ok){if(check(name,ok))return true;finish();return false;};
    const auto next=[&](int stage){t.stage=stage;t.entered=elapsed();};
    const auto sameMap=[&]{return t.originalWorld==&level.world()&&level.name==t.map&&startTime==t.opened;};
    const auto nearPoint=[&](Vec3 a,Vec3 b,float epsilon){return dot(a-b,a-b)<=epsilon*epsilon;};
    const auto selectAt=[&](CustomDuelEditor::Point which,Vec3 desired,bool commit){
        const auto* projection=mapProjection(textOf(level.name));if(!projection)return false;
        duelEditor.select(which);duelEditor.pickMap(projection->project(desired),*projection,level.world(),level.map.fallZones);
        const auto& candidates=duelEditor.mapCandidates();if(candidates.empty())return false;
        size_t best=0;for(size_t i=1;i<candidates.size();i++)if(std::fabs(candidates[i].z-desired.z)<std::fabs(candidates[best].z-desired.z))best=i;
        if(std::fabs(candidates[best].z-desired.z)>25)return false;
        duelEditor.mapChoice(int(best));return !commit||duelEditor.applyMap(level.world(),level.map.fallZones);
    };
    const auto* c=customDuelConfig();
    const auto score=[&](int won,int lost){return drill&&drill->score()&&drill->score()->first==won&&drill->score()->second==lost;};
    const auto opponentSpawned=[&]{return bots.list.size()==1&&bots.list[0].alive&&bots.list[0].exists;};
    if(t.stage!=0&&elapsed()-t.entered>10){check("stage timeout",false);std::ofstream(path,std::ios::app)<<"STAGE\t"<<t.stage<<"\n";finish();return;}
    if(t.stage==0){
        if(elapsed()<.4||!level.hasMap)return;
        std::ofstream(path)<<"STATUS\tCHECK\tSECONDS\n";
        if(!need("Ascent map loaded",level.name==L"Ascent"&&level.world().triangles()>100000))return;
        t.originalWorld=&level.world();t.map=level.name;t.opened=startTime;
        settings.keys.bind(ActMenu,0,VK_ESCAPE);
        goCustomDuel(level.name);if(!need("same-map editor opens",duelEditor.editing()&&sameMap()&&!customDuelConfig()))return;
        if(!need("map picker player floor chosen",selectAt(CustomDuelEditor::Point::Player,t.firstPlayer,true)))return;
        if(!need("map picker opponent floor chosen",selectAt(CustomDuelEditor::Point::Bot,t.firstBot,true)&&duelEditor.ready()))return;
        t.firstPlayer=duelEditor.config().playerStart;t.firstBot=duelEditor.config().botStart;
        duelEditor.config().skillsEnabled=false;
        if(!need("draft disables abilities",!duelEditor.config().skillsEnabled))return;
        next(1);return;
    }
    if(t.stage==1){
        if(elapsed()-t.entered<.15)return;
        renderer.saveBmp((test.folder/L"duel-editor.bmp").wstring());
        if(!need("UI apply starts duel",applyCustomDuelEditor()&&customDuelConfig()&&!duelEditor.editing()&&sameMap()))return;
        c=customDuelConfig();t.round=drill.get();if(!need("initial config exact and abilities off",c&&!c->skillsEnabled&&nearPoint(c->playerStart,t.firstPlayer,2)&&nearPoint(c->botStart,t.firstBot,2)&&!usesAbilities()))return;
        if(!need("one bot rule",bots.rules.living==1))return;
        next(2);return;
    }
    if(t.stage==2){
        if(!opponentSpawned())return;
        if(!need("exact first bot spawn and facing",nearPoint(bots.list[0].j.pos,t.firstBot,15)&&std::abs(std::remainder(bots.list[0].yaw-c->botYaw,6.2831853f))<.15f))return;
        if(!need("player exact first spawn",nearPoint(player.pos,t.firstPlayer,15)&&drill->holds()))return;
        if(!need("no extra ally",!bots.practiceAlly))return;
        next(3);return;
    }
    if(t.stage==3){
        if(drill->holds())return;
        if(!need("duel becomes active",alive&&opponentSpawned()&&!roundChoiceOpen&&score(0,0)))return;
        t.charges=abilities?abilities->slots[AbilityQ].charges:-1;
        abilityClicks.clicked[AbilityQ]=true;
        next(4);return;
    }
    if(t.stage==4){
        if(elapsed()-t.entered<.12)return;
        if(!need("disabled skill input cannot consume a charge",!usesAbilities()&&(!abilities||abilities->slots[AbilityQ].charges==t.charges)))return;
        if(!need("player and opponent alive before lethal test",alive&&opponentSpawned()))return;
        bots.abilityDamage(0,500.f,player.pos);
        if(!need("actual native lethal damage awards player win",score(1,0)&&!bots.list[0].alive))return;
        next(5);return;
    }
    if(t.stage==5){
        if(!opponentSpawned())return;
        if(!need("automatic win reset kept score and map",drill.get()==t.round&&score(1,0)&&sameMap()&&!roundChoiceOpen&&!ui.menuOpen))return;
        if(!need("same opponent position and full player life",nearPoint(bots.list[0].j.pos,t.firstBot,15)&&nearPoint(player.pos,t.firstPlayer,15)&&life>=149.f))return;
        renderer.saveBmp((test.folder/L"duel-after-win.bmp").wstring());
        openCustomDuelEditor(false);
        if(!need("reopen editor while active keeps previous duel",duelEditor.editing()&&customDuelConfig()&&drill.get()==t.round&&sameMap()))return;
        const Vec3 old=duelEditor.config().botStart;
        if(!need("overlapping draft refused and old bot retained",!selectAt(CustomDuelEditor::Point::Bot,t.firstPlayer,true)&&nearPoint(duelEditor.config().botStart,old,2)))return;
        bool moved=false;
        const Vec3 towards=t.firstPlayer-t.firstBot;
        for(Vec3 off:{towards*.22f,towards*.4f,Vec3{200,0,0},Vec3{-200,0,0},Vec3{0,200,0},Vec3{0,-200,0},Vec3{250,250,0},Vec3{-250,-250,0}}){
            if(!selectAt(CustomDuelEditor::Point::Bot,t.firstBot+off,false))continue;
            const auto candidate=duelEditor.candidate();if(!candidate||nearPoint(*candidate,old,140))continue;
            DuelConfig proposal=duelEditor.config();proposal.botStart=*candidate;
            if(!validateDuelConfig(proposal,level.world(),level.map.fallZones).empty()||!canDuelNavigate(proposal,level.world(),nullptr))continue;
            if(duelEditor.applyMap(level.world(),level.map.fallZones)){moved=true;break;}
        }
        if(!need("live reconfigure picks a different valid enemy location",moved))return;
        t.changedBot=duelEditor.config().botStart;
        duelEditor.config().skillsEnabled=true;
        next(6);return;
    }
    if(t.stage==6){
        if(elapsed()-t.entered<.18)return;
        renderer.saveBmp((test.folder/L"duel-live-editor.bmp").wstring());
        if(!need("UI apply reconfigures same map without reload",applyCustomDuelEditor()&&sameMap()&&score(0,0)&&!roundChoiceOpen))return;
        c=customDuelConfig();if(!need("new enemy spawn and skills on",c&&c->skillsEnabled&&nearPoint(c->botStart,t.changedBot,2)&&nearPoint(c->playerStart,t.firstPlayer,2)))return;
        t.round=drill.get();next(7);return;
    }
    if(t.stage==7){
        if(!opponentSpawned())return;
        if(!need("reconfigured bot actually appears at new position",nearPoint(bots.list[0].j.pos,t.changedBot,15)&&sameMap()))return;
        next(8);return;
    }
    if(t.stage==8){
        if(drill->holds()||!abilities)return;
        if(!need("enabled skills available in live duel",usesAbilities()&&alive&&opponentSpawned()))return;
        t.charges=abilities->slots[AbilityQ].charges;abilityClicks.clicked[AbilityQ]=true;
        next(9);return;
    }
    if(t.stage==9){
        if(elapsed()-t.entered<.22)return;
        if(!need("enabled real Q ability consumes charge",usesAbilities()&&abilities&&t.charges>0&&abilities->slots[AbilityQ].charges<t.charges))return;
        // The same damage path used in existing VAL_ACTION tests, not a forced scoreboard edit.
        if(!need("player alive before enemy lethal test",alive&&life>0))return;
        BotShot shot;shot.from=player.pos+Vec3{200,0,165};shot.dist=200;shot.damage=500;shot.dir={-1,0,0};bots.shots.push_back(shot);suffer(camera.eye);
        if(!need("native enemy lethal damage awards loss",life<=0&&score(0,1)))return;
        next(10);return;
    }
    if(t.stage==10){
        if(life<=0||!opponentSpawned()||!drill->holds())return;
        if(!need("automatic loss reset no retry or map menu",score(0,1)&&drill.get()==t.round&&sameMap()&&!roundChoiceOpen&&!ui.menuOpen))return;
        if(!need("loss reset restores player and opponent positions",nearPoint(player.pos,t.firstPlayer,15)&&nearPoint(bots.list[0].j.pos,t.changedBot,15)&&life>=149.f))return;
        if(!need("loss reset restores Q charge",abilities&&abilities->slots[AbilityQ].charges==t.charges))return;
        const float at=float(elapsed())+.12f;
        test.keys.push_back({VK_ESCAPE,at,at+.14f});
        next(11);return;
    }
    if(t.stage==11){
        if(!ui.menuOpen)return;
        if(!need("real synthetic Escape opens menu without ending duel",customDuelConfig()&&sameMap()&&score(0,1)))return;
        next(12);return;
    }
    if(t.stage==12){
        if(elapsed()-t.entered<.15)return;
        renderer.saveBmp((test.folder/L"duel-escape-menu.bmp").wstring());
        openCustomDuelEditor(false);discardCustomDuelEditor();
        if(!need("discard editor preserves active duel",!duelEditor.editing()&&customDuelConfig()&&sameMap()&&score(0,1)))return;
        endCustomDuel();
        if(!need("leave duel returns to free map without reload",!customDuelConfig()&&sameMap()&&!roundChoiceOpen))return;
        finish();return;
    }
    return;
}
