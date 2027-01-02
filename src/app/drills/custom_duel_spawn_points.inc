// V27 TEST ONLY, activated by --test VAL_ACTION=custom-duel-spawn-points.
if(test.on&&test.action=="custom-duel-spawn-points"){
    struct T{int stage=0,checks=0,failed=0,rounds=0;double phase=0,opened=0;const World* world=nullptr;std::wstring map;DuelConfig cfg;Vec3 previous{};bool hasPrevious=false,finished=false;};
    static T t;if(t.finished)return;const auto out=test.folder/L"custom-duel-spawn-points.tsv";
    auto check=[&](const char* label,bool ok){++t.checks;t.failed+=!ok;std::ofstream(out,std::ios::app)<<(ok?"PASS":"FAIL")<<"\t"<<label<<"\t"<<elapsed()<<"\n";return ok;};
    auto finish=[&](){t.finished=true;std::ofstream(out,std::ios::app)<<"RESULT\t"<<(t.failed?"FAIL":"PASS")<<"\t"<<t.checks<<"\t"<<t.failed<<"\n";test.time=elapsed()+.2;};
    auto need=[&](const char* label,bool ok){if(check(label,ok))return true;finish();return false;};
    auto next=[&](int stage){t.stage=stage;t.phase=elapsed();};
    auto same=[&](){return &level.world()==t.world&&level.name==t.map&&startTime==t.opened;};
    auto nearPoint=[&](Vec3 a,Vec3 b,float eps){return dot(a-b,a-b)<=eps*eps;};
    auto facing=[&](float a,float b){return std::abs(std::remainder(a-b,6.2831853f))<.15f;};
    auto opponent=[&](){return bots.list.size()==1&&bots.list[0].alive&&bots.list[0].exists;};
    auto duel=dynamic_cast<const CustomDuel*>(drill.get());
    auto matchesExtras=[&](const DuelConfig& c){if(c.botSpawnPoints.size()!=t.cfg.botSpawnPoints.size())return false;for(size_t i=0;i<c.botSpawnPoints.size();++i)if(!nearPoint(c.botSpawnPoints[i].pos,t.cfg.botSpawnPoints[i].pos,1)||!facing(c.botSpawnPoints[i].yaw,t.cfg.botSpawnPoints[i].yaw))return false;return true;};
    if(t.stage&&elapsed()-t.phase>12){check("stage timeout",false);std::ofstream(out,std::ios::app)<<"STAGE\t"<<t.stage<<"\n";finish();return;}
    if(t.stage==0){
        if(elapsed()<.4||!level.hasMap)return;std::ofstream(out)<<"STATUS\tCHECK\tSECONDS\n";t.world=&level.world();t.map=level.name;t.opened=startTime;
        if(!need("Ascent real native map",level.name==L"Ascent"&&level.world().triangles()>100000))return;
        t.cfg.playerStart={4905.58f,-3402.21f,400.f};t.cfg.botStart={4055.58f,-4181.79f,400.f};t.cfg.skillsEnabled=false;t.cfg.botMoves=false;t.cfg.botRank=0;t.cfg.botSpawnRadius=700;
        t.cfg.playerYaw=.75f;t.cfg.botYaw=-.3f;t.cfg.botSpawnMode=DuelBotSpawnMode::Points;
        // Deterministic independent real-map candidates, authored with distinct yaw values,
        // not used directly as circle spawns once explicit mode selected.
        for(Vec3 p:duelSpawnCandidates(t.cfg,level.world(),nullptr,level.map.fallZones)){
            if(nearPoint(p,t.cfg.botStart,150))continue;
            if(std::any_of(t.cfg.botSpawnPoints.begin(),t.cfg.botSpawnPoints.end(),[&](const auto& q){return nearPoint(p,q.pos,150);}))continue;
            t.cfg.botSpawnPoints.push_back({p,.5f+float(t.cfg.botSpawnPoints.size())*.8f});
            if(t.cfg.botSpawnPoints.size()==4)break;
        }
        if(!need("Four authored distinct terrain-certified point extras available",t.cfg.botSpawnPoints.size()==4))return;
        if(!need("Start explicit authored pool on existing map",beginCustomDuel(t.cfg)&&same()))return;
        duel=dynamic_cast<const CustomDuel*>(drill.get());
        if(!need("Five valid points including primary, no rejected extras",duel&&duel->spawnCandidateCount()==5&&duel->invalidSpawnPointCount()==0&&effectiveBotSpawnMode(duel->config())==DuelBotSpawnMode::Points))return;
        next(1);return;
    }
    if(t.stage==1){
        if(!opponent()||!duel||!drill->holds())return;
        const Vec3 actual=duel->actualBotStart();const float yaw=duel->actualBotYaw();
        bool authored=nearPoint(actual,t.cfg.botStart,1)&&facing(yaw,t.cfg.botYaw);
        for(const auto& p:t.cfg.botSpawnPoints)authored|=nearPoint(actual,p.pos,1)&&facing(yaw,p.yaw);
        if(!need("Native round chooses an authored point and its exact individual yaw",authored&&nearPoint(bots.list[0].j.pos,actual,15)&&facing(bots.list[0].yaw,yaw)))return;
        if(!need("Player fixed, authored point list unmodified",same()&&nearPoint(player.pos,t.cfg.playerStart,15)&&nearPoint(duel->config().botStart,t.cfg.botStart,1)&&matchesExtras(duel->config())))return;
        if(t.hasPrevious&&!need("No immediate duplicate authored point",!nearPoint(actual,t.previous,1)))return;
        t.previous=actual;t.hasPrevious=true;++t.rounds;
        if(t.rounds>=6){
            if(!need("Five native completed rounds, same map",drill->score()&&drill->score()->first==5&&same()))return;
            openCustomDuelEditor(false);test.menu=true;next(3);return;
        }
        next(2);return;
    }
    if(t.stage==2){
        if(!opponent()||!alive||drill->holds())return;
        bots.abilityDamage(0,500.f,player.pos);
        if(!need("Native lethal damage ends point-mode round",!bots.list[0].alive&&drill->score()&&drill->score()->first==t.rounds))return;
        next(1);return;
    }
    if(t.stage==3){
        if(elapsed()-t.phase<.18)return;
        if(!need("Actual editor retains explicit mode and authored points",duelEditor.editing()&&effectiveBotSpawnMode(duelEditor.config())==DuelBotSpawnMode::Points&&matchesExtras(duelEditor.config())))return;
        renderer.saveBmp((test.folder/L"authored-points-editor-menu.bmp").wstring());
        test.menu=false;discardCustomDuelEditor();
        if(!need("Swap player/primary through actual App action retains extras",swapCustomDuelSpawns()&&same()&&customDuelConfig()&&nearPoint(customDuelConfig()->playerStart,t.cfg.botStart,1)&&nearPoint(customDuelConfig()->botStart,t.cfg.playerStart,1)&&facing(customDuelConfig()->botYaw,t.cfg.playerYaw)&&matchesExtras(*customDuelConfig())))return;
        next(4);return;
    }
    if(t.stage==4){
        if(!opponent()||!duel||!drill->holds())return;
        if(!need("Swap physically spawns player at old authored primary",nearPoint(player.pos,t.cfg.botStart,15)&&same()&&duel->spawnCandidateCount()>=1))return;
        DuelConfig fallback=duel->config();fallback.botSpawnPoints={{fallback.playerStart,0},{fallback.botStart,.6f},{{0,0,200000},0}};
        if(!need("Invalid authored alternatives reconfigure without corrupting primary",beginCustomDuel(fallback)&&same()))return;
        next(5);return;
    }
    if(t.stage==5){
        if(!opponent()||!duel||!drill->holds())return;
        if(!need("Invalid extras rejected with exact primary fallback",duel->spawnCandidateCount()==1&&duel->invalidSpawnPointCount()==3&&nearPoint(bots.list[0].j.pos,t.cfg.playerStart,15)))return;
        DuelConfig nextCfg=t.cfg;nextCfg.botSpawnMode=DuelBotSpawnMode::Circle;
        if(!need("Switch back to explicit circle without deleting authored points",beginCustomDuel(nextCfg)&&same()&&matchesExtras(*customDuelConfig())))return;next(6);return;
    }
    if(t.stage==6){
        if(!opponent()||!duel||!drill->holds())return;
        if(!need("Circle ignores dormant authored list and uses actual alternate",duel->spawnCandidateCount()>5&&nearPoint(bots.list[0].j.pos,duel->actualBotStart(),15)&&std::hypot(duel->actualBotStart().x-t.cfg.botStart.x,duel->actualBotStart().y-t.cfg.botStart.y)<=700.1f))return;
        DuelConfig nextCfg=t.cfg;nextCfg.botSpawnMode=DuelBotSpawnMode::Fixed;
        if(!need("Switch to explicit Fixed retaining dormant radius and points",beginCustomDuel(nextCfg)&&same()&&customDuelConfig()->botSpawnRadius==700&&matchesExtras(*customDuelConfig())))return;next(7);return;
    }
    if(t.stage==7){
        if(!opponent()||!duel||!drill->holds())return;
        if(!need("Fixed physically restores exact authored primary and yaw",duel->spawnCandidateCount()==0&&nearPoint(bots.list[0].j.pos,t.cfg.botStart,15)&&facing(bots.list[0].yaw,t.cfg.botYaw)&&same()))return;
        finish();return;
    }
    return;
}
