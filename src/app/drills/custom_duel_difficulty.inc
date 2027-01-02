// V25 TEST ONLY: no production state or input changes outside explicit --test action.
if(test.on&&test.action=="custom-duel-difficulty"){
    struct T{int stage=0,checks=0,failed=0;double phase=0,opened=0;float ironReaction=0,ironError=0,maxDisplacement=0;int shots=0;bool finished=false;const World* world=nullptr;std::wstring map;DuelConfig cfg;};
    static T t;if(t.finished)return;
    const auto out=test.folder/L"custom-duel-difficulty.tsv";
    auto check=[&](const char* label,bool ok){++t.checks;t.failed+=!ok;std::ofstream(out,std::ios::app)<<(ok?"PASS":"FAIL")<<"\t"<<label<<"\t"<<elapsed()<<"\n";return ok;};
    auto finish=[&](){t.finished=true;std::ofstream(out,std::ios::app)<<"RESULT\t"<<(t.failed?"FAIL":"PASS")<<"\t"<<t.checks<<"\t"<<t.failed<<"\n";test.time=elapsed()+.2;};
    auto need=[&](const char* label,bool ok){if(check(label,ok))return true;finish();return false;};
    auto next=[&](int stage){t.stage=stage;t.phase=elapsed();};
    auto same=[&](){return &level.world()==t.world&&level.name==t.map&&startTime==t.opened;};
    auto nearPoint=[&](Vec3 a,Vec3 b,float eps){return dot(a-b,a-b)<=eps*eps;};
    auto opponent=[&](){return bots.list.size()==1&&bots.list[0].alive&&bots.list[0].exists;};
    auto config=customDuelConfig();
    if(t.stage&&elapsed()-t.phase>12){check("stage timeout",false);std::ofstream(out,std::ios::app)<<"STAGE\t"<<t.stage<<"\n";finish();return;}
    if(t.stage==0){
        if(elapsed()<.4||!level.hasMap)return;
        std::ofstream(out)<<"STATUS\tCHECK\tSECONDS\n";t.world=&level.world();t.map=level.name;t.opened=startTime;
        if(!need("Ascent real map ready",level.name==L"Ascent"&&level.world().triangles()>100000))return;
        t.cfg.playerStart={4905.58f,-3402.21f,400.f};t.cfg.skillsEnabled=false;t.cfg.botMoves=false;t.cfg.botRank=0;
        bool found=false;
        for(float radius:{1100.f,850.f,650.f,1400.f,500.f}){for(int a=0;a<24;++a){float rad=float(a)*6.2831853f/24;Vec3 p=t.cfg.playerStart+Vec3{std::cos(rad)*radius,std::sin(rad)*radius,0};
            auto hit=level.world().raycast(p+Vec3{0,0,60},p-Vec3{0,0,60},true);if(!hit.found)continue;p.z+=63-120*hit.t;t.cfg.botStart=p;
            if(!validateDuelConfig(t.cfg,level.world(),level.map.fallZones).empty()||!level.world().sees(p+Vec3{0,0,165},t.cfg.playerStart+Vec3{0,0,165}))continue;
            found=true;break;}if(found)break;}
        if(!need("Safe clear line of sight test points",found))return;
        const Vec3 d=t.cfg.botStart-t.cfg.playerStart;t.cfg.playerYaw=std::atan2(d.y,d.x);t.cfg.botYaw=std::atan2(-d.y,-d.x);
        if(!need("Start stationary Iron duel",beginCustomDuel(t.cfg)&&same()&&customDuelConfig()&&customDuelConfig()->botRank==0&&!customDuelConfig()->botMoves))return;next(1);return;
    }
    if(t.stage==1){if(!opponent())return;
        if(!need("Stationary exact spawn before countdown",drill->holds()&&nearPoint(bots.list[0].j.pos,t.cfg.botStart,15)))return;next(2);return;}
    if(t.stage==2){
        if(!opponent()){check("opponent alive throughout ready",false);finish();return;}
        t.maxDisplacement=std::max(t.maxDisplacement,std::hypot(bots.list[0].j.pos.x-t.cfg.botStart.x,bots.list[0].j.pos.y-t.cfg.botStart.y));
        if(drill->holds()||!bots.rules.shootBack)return;
        if(!need("Stationary bot holds authored point throughout ready",t.maxDisplacement<12.f))return;
        t.ironReaction=bots.rules.reaction;t.ironError=bots.rules.error;
        if(!need("Iron actual combat rules active",bots.rules.shootBack&&std::abs(t.ironReaction-.95f)<.01f&&std::abs(t.ironError-11.f)<.01f))return;
        next(3);return;
    }
    if(t.stage==3){
        if(!opponent()){check("opponent exists during aim/fire",false);finish();return;}
        t.maxDisplacement=std::max(t.maxDisplacement,std::hypot(bots.list[0].j.pos.x-t.cfg.botStart.x,bots.list[0].j.pos.y-t.cfg.botStart.y));
        if(bots.list[0].nShot==0&&life>=149)return;
        if(!need("Stationary opponent natively aimed and fired",bots.list[0].nShot>0||life<149))return;
        if(!need("Stationary bot stayed in place after real shot",t.maxDisplacement<12.f&&same()))return;
        renderer.saveBmp((test.folder/L"stationary-iron-shot.bmp").wstring());
        t.cfg.botRank=8;if(!need("Live reconfigure to Radiant on same map",beginCustomDuel(t.cfg)&&same()&&customDuelConfig()->botRank==8))return;next(4);return;
    }
    if(t.stage==4){
        if(!opponent()||drill->holds()||!bots.rules.shootBack)return;
        if(!need("Radiant native reaction and error improve",bots.rules.reaction<t.ironReaction*.5f&&bots.rules.error<t.ironError*.5f&&bots.rules.shootBack&&!customDuelConfig()->botMoves))return;
        if(!need("Global difficulty unchanged",int(settings.botsRank)==0))return;
        t.cfg.botRank=0;t.cfg.botMoves=true;
        if(!need("Live enable movement with Iron rank",beginCustomDuel(t.cfg)&&same()&&customDuelConfig()->botMoves))return;next(5);return;
    }
    if(t.stage==5){
        if(!opponent()||drill->holds()||!bots.rules.shootBack)return;
        if(!need("Moving mode has same difficulty and native firing",std::abs(bots.rules.reaction-t.ironReaction)<.001f&&bots.rules.shootBack))return;
        t.maxDisplacement=0;next(6);return;
    }
    if(t.stage==6){
        if(!opponent()||drill->holds()||!bots.rules.shootBack)return;
        t.maxDisplacement=std::max(t.maxDisplacement,std::hypot(bots.list[0].j.pos.x-t.cfg.botStart.x,bots.list[0].j.pos.y-t.cfg.botStart.y));
        if(t.maxDisplacement<25.f)return;
        if(!need("Native opponent moves again at same difficulty",t.maxDisplacement>=25&&same()))return;
        renderer.saveBmp((test.folder/L"moving-iron.bmp").wstring());
        if(!need("Swap positions through live App action",swapCustomDuelSpawns()&&same()))return;
        config=customDuelConfig();if(!need("Swap exact paired author positions/yaws, rank and movement",config&&nearPoint(config->playerStart,t.cfg.botStart,2)&&nearPoint(config->botStart,t.cfg.playerStart,2)&&std::abs(config->playerYaw-t.cfg.botYaw)<.001f&&std::abs(config->botYaw-t.cfg.playerYaw)<.001f&&config->botRank==0&&config->botMoves))return;
        next(7);return;
    }
    if(t.stage==7){
        if(!opponent()||!drill->holds())return;
        if(!need("Swapped both players physically spawned in same map",nearPoint(player.pos,t.cfg.botStart,15)&&nearPoint(bots.list[0].j.pos,t.cfg.playerStart,15)&&same()))return;
        settings.keys.bind(ActSwapDuelSpawns,0,VK_F10);
        const float at=float(elapsed())+.12f;test.keys.push_back({VK_F10,at,at+.14f});next(8);return;
    }
    if(t.stage==8){
        config=customDuelConfig();if(!config||!nearPoint(config->playerStart,t.cfg.playerStart,2))return;
        if(!need("Configured synthetic shortcut swapped authored centers back",nearPoint(config->botStart,t.cfg.botStart,2)&&std::abs(config->playerYaw-t.cfg.playerYaw)<.001f&&std::abs(config->botYaw-t.cfg.botYaw)<.001f&&same()))return;
        next(9);return;
    }
    if(t.stage==9){if(!opponent()||!drill->holds())return;
        if(!need("Shortcut swapped physical spawns on same map",nearPoint(player.pos,t.cfg.playerStart,15)&&nearPoint(bots.list[0].j.pos,t.cfg.botStart,15)))return;
        finish();return;}
    return;
}
