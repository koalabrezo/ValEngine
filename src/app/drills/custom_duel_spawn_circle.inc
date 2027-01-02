// V26 TEST ONLY: actual App and Bot round lifecycle, not direct Position changes.
if(test.on&&test.action=="custom-duel-spawn-circle"){
    struct T{int stage=0,checks=0,failed=0,rounds=0;double phase=0,opened=0;const World* world=nullptr;std::wstring map;DuelConfig cfg;Vec3 previous{};bool hasPrevious=false,finished=false;};
    static T t;if(t.finished)return;
    const auto out=test.folder/L"custom-duel-spawn-circle.tsv";
    auto check=[&](const char* label,bool ok){++t.checks;t.failed+=!ok;std::ofstream(out,std::ios::app)<<(ok?"PASS":"FAIL")<<"\t"<<label<<"\t"<<elapsed()<<"\n";return ok;};
    auto finish=[&](){t.finished=true;std::ofstream(out,std::ios::app)<<"RESULT\t"<<(t.failed?"FAIL":"PASS")<<"\t"<<t.checks<<"\t"<<t.failed<<"\n";test.time=elapsed()+.2;};
    auto need=[&](const char* label,bool ok){if(check(label,ok))return true;finish();return false;};
    auto next=[&](int stage){t.stage=stage;t.phase=elapsed();};
    auto same=[&](){return &level.world()==t.world&&level.name==t.map&&startTime==t.opened;};
    auto nearPoint=[&](Vec3 a,Vec3 b,float eps){return dot(a-b,a-b)<=eps*eps;};
    auto opponent=[&](){return bots.list.size()==1&&bots.list[0].alive&&bots.list[0].exists;};
    auto duel=dynamic_cast<const CustomDuel*>(drill.get());
    if(t.stage&&elapsed()-t.phase>12){check("stage timeout",false);std::ofstream(out,std::ios::app)<<"STAGE\t"<<t.stage<<"\n";finish();return;}
    if(t.stage==0){
        if(elapsed()<.4||!level.hasMap)return;std::ofstream(out)<<"STATUS\tCHECK\tSECONDS\n";t.world=&level.world();t.map=level.name;t.opened=startTime;
        if(!need("Ascent real map loaded",level.name==L"Ascent"&&level.world().triangles()>100000))return;
        t.cfg.playerStart={4905.58f,-3402.21f,400.f};t.cfg.botStart={4055.58f,-4181.79f,400.f};t.cfg.skillsEnabled=false;t.cfg.botMoves=false;t.cfg.botRank=0;
        const Vec3 d=t.cfg.botStart-t.cfg.playerStart;t.cfg.playerYaw=std::atan2(d.y,d.x);t.cfg.botYaw=std::atan2(-d.y,-d.x);
        if(!need("Initial zero radius selects fixed authored spawn",beginCustomDuel(t.cfg)&&same()))return;next(1);return;
    }
    if(t.stage==1){
        if(!opponent()||!duel)return;
        if(!need("Actual fixed center exact",duel->spawnCandidateCount()==0&&nearPoint(bots.list[0].j.pos,t.cfg.botStart,15)&&nearPoint(duel->actualBotStart(),t.cfg.botStart,1)))return;
        t.cfg.botSpawnRadius=700;
        if(!need("Reconfigure to 7m radius on existing map",beginCustomDuel(t.cfg)&&same()))return;
        duel=dynamic_cast<const CustomDuel*>(drill.get());
        if(!need("Real map has multiple certified alternatives",duel&&duel->spawnCandidateCount()>=2))return;next(2);return;
    }
    if(t.stage==2){
        if(!opponent()||!duel||!drill->holds())return;
        const Vec3 actual=duel->actualBotStart();
        if(!need("Random round spawns physically at certified alternate",nearPoint(bots.list[0].j.pos,actual,15)&&!nearPoint(actual,t.cfg.botStart,20)))return;
        if(!need("Actual random point is within seven meters and original floor band",std::hypot(actual.x-t.cfg.botStart.x,actual.y-t.cfg.botStart.y)<=700.1f&&std::abs(actual.z-t.cfg.botStart.z)<=90.f&&validateDuelSpawn(actual,level.world(),level.map.fallZones).empty()))return;
        if(!need("Player and authored center remain fixed",same()&&nearPoint(player.pos,t.cfg.playerStart,15)&&nearPoint(duel->config().botStart,t.cfg.botStart,1)&&duel->config().botSpawnRadius==700))return;
        if(t.hasPrevious&&!need("Successive native rounds have different random point",!nearPoint(actual,t.previous,1)))return;
        t.previous=actual;t.hasPrevious=true;++t.rounds;
        if(t.rounds>=4){
            if(!need("Three real round outcomes counted, map unchanged",drill->score()&&drill->score()->first==3&&same()))return;
            renderer.saveBmp((test.folder/L"random-round-four.bmp").wstring());
            openCustomDuelEditor(false);test.menu=true;next(4);return;
        }
        next(3);return;
    }
    if(t.stage==3){
        if(!opponent()||!alive||drill->holds())return;
        bots.abilityDamage(0,500.f,player.pos);
        if(!need("Native lethal damage triggers round completion",!bots.list[0].alive&&drill->score()&&drill->score()->first==t.rounds))return;
        next(2);return;
    }
    if(t.stage==4){
        if(elapsed()-t.phase<.18)return;
        if(!need("Active editor retains center/radius rather than actual random point",duelEditor.editing()&&duelEditor.config().botSpawnRadius==700&&nearPoint(duelEditor.config().botStart,t.cfg.botStart,1)))return;
        renderer.saveBmp((test.folder/L"random-circle-editor-menu.bmp").wstring());
        test.menu=false;discardCustomDuelEditor();
        if(!need("Swap uses authored center and keeps radius on same map",swapCustomDuelSpawns()&&same()&&customDuelConfig()&&customDuelConfig()->botSpawnRadius==700&&nearPoint(customDuelConfig()->playerStart,t.cfg.botStart,1)&&nearPoint(customDuelConfig()->botStart,t.cfg.playerStart,1)))return;
        next(5);return;
    }
    if(t.stage==5){
        if(!opponent()||!duel||!drill->holds())return;
        const Vec3 actual=duel->actualBotStart();
        if(!need("Swapped opponent physically spawns within new authored circle",nearPoint(player.pos,t.cfg.botStart,15)&&nearPoint(bots.list[0].j.pos,actual,15)&&std::hypot(actual.x-t.cfg.playerStart.x,actual.y-t.cfg.playerStart.y)<=700.1f&&same()))return;
        DuelConfig fixed=duel->config();fixed.botSpawnRadius=0;if(!need("Live disable circle preserves authored swapped center",beginCustomDuel(fixed)&&same()))return;next(6);return;
    }
    if(t.stage==6){
        if(!opponent()||!duel||!drill->holds())return;
        if(!need("Disabled radius restores exact fixed opponent center",duel->spawnCandidateCount()==0&&nearPoint(bots.list[0].j.pos,t.cfg.playerStart,15)&&same()))return;
        finish();return;
    }
    return;
}
