// V27 TEST ONLY. Exercises actual default/control input readKeys and editor frame.
if(test.on&&test.action=="custom-duel-spawn-keys"){
    struct T{int stage=0,checks=0,failed=0;double phase=0,opened=0;const World* world=nullptr;std::wstring map;DuelConfig cfg;std::vector<Vec3> candidates;Vec3 first{},second{};float radius=0;bool finished=false;};
    static T t;if(t.finished)return;const auto out=test.folder/L"custom-duel-spawn-keys.tsv";
    auto check=[&](const char* label,bool ok){++t.checks;t.failed+=!ok;std::ofstream(out,std::ios::app)<<(ok?"PASS":"FAIL")<<"\t"<<label<<"\t"<<elapsed()<<"\n";return ok;};
    auto finish=[&](){t.finished=true;std::ofstream(out,std::ios::app)<<"RESULT\t"<<(t.failed?"FAIL":"PASS")<<"\t"<<t.checks<<"\t"<<t.failed<<"\n";test.time=elapsed()+.2;};
    auto need=[&](const char* label,bool ok){if(check(label,ok))return true;finish();return false;};
    auto next=[&](int stage){t.stage=stage;t.phase=elapsed();};
    auto same=[&](){return &level.world()==t.world&&level.name==t.map&&startTime==t.opened;};
    auto nearPoint=[&](Vec3 a,Vec3 b,float eps){return dot(a-b,a-b)<=eps*eps;};
    auto key=[&](int k,bool wheel=false){const float at=float(elapsed())+.1f;test.keys.push_back({k,at,at+(wheel?.012f:.10f)});};
    auto editorMode=[&](){return effectiveBotSpawnMode(duelEditor.config());};
    const auto extras=[&]()->const std::vector<DuelBotSpawn>&{return duelEditor.config().botSpawnPoints;};
    const auto mapPick=[&](Vec3 desired){
        const auto* projection=mapProjection(textOf(level.name));if(!projection)return false;
        duelEditor.pickMap(projection->project(desired),*projection,level.world(),level.map.fallZones);
        const auto& options=duelEditor.mapCandidates();if(options.empty())return false;
        size_t best=0;for(size_t i=1;i<options.size();++i)if(std::fabs(options[i].z-desired.z)<std::fabs(options[best].z-desired.z))best=i;
        if(std::fabs(options[best].z-desired.z)>25)return false;
        duelEditor.mapChoice(int(best));return duelEditor.applyMap(level.world(),level.map.fallZones);
    };
    if(t.stage&&elapsed()-t.phase>10){check("stage timeout",false);std::ofstream(out,std::ios::app)<<"STAGE\t"<<t.stage<<"\n";finish();return;}
    if(t.stage==0){
        if(elapsed()<.4||!level.hasMap)return;std::ofstream(out)<<"STATUS\tCHECK\tSECONDS\n";t.world=&level.world();t.map=level.name;t.opened=startTime;
        if(!need("Real Ascent map and native key defaults",level.name==L"Ascent"&&level.world().triangles()>100000))return;
        Keys defaults;if(!need("Default quick controls are F7/F8/F9",defaults.first(ActDuelCircle)==VK_F7&&defaults.first(ActDuelAddPoints)==VK_F8&&defaults.first(ActDuelDeletePoint)==VK_F9))return;
        settings.keys.bind(ActDuelCircle,0,VK_F7);settings.keys.bind(ActDuelAddPoints,0,VK_F8);settings.keys.bind(ActDuelDeletePoint,0,VK_F9);settings.keys.bind(ActFire,0,VK_LBUTTON);settings.keys.bind(ActUse,0,'F');
        t.cfg.playerStart={4905.58f,-3402.21f,400.f};t.cfg.botStart={4055.58f,-4181.79f,400.f};t.cfg.skillsEnabled=false;t.cfg.botMoves=false;t.cfg.botRank=0;t.cfg.botSpawnMode=DuelBotSpawnMode::Fixed;
        t.cfg.playerYaw=.75f;t.cfg.botYaw=-.3f;
        DuelConfig area=t.cfg;area.botSpawnRadius=700;t.candidates=duelSpawnCandidates(area,level.world(),nullptr,level.map.fallZones);
        if(!need("Safe real terrain candidates available",t.candidates.size()>=5&&beginCustomDuel(t.cfg)&&same()))return;
        openCustomDuelEditor(true);
        if(!need("Actual flying editor open in fixed mode",duelEditor.editing()&&!ui.menuOpen&&editorMode()==DuelBotSpawnMode::Fixed&&duelEditor.ready()))return;
        key(VK_F7);next(1);return;
    }
    if(t.stage==1){
        if(elapsed()-t.phase<.24)return;
        if(!need("Actual F7 switches fixed to circle with finite positive default radius",editorMode()==DuelBotSpawnMode::Circle&&std::isfinite(duelEditor.config().botSpawnRadius)&&duelEditor.config().botSpawnRadius>=100.f))return;
        t.radius=duelEditor.config().botSpawnRadius;key(kWheelUp,true);next(2);return;
    }
    if(t.stage==2){
        if(elapsed()-t.phase<.24)return;
        if(!need("Single fake wheel-up increases radius exactly 1m",editorMode()==DuelBotSpawnMode::Circle&&std::abs(duelEditor.config().botSpawnRadius-t.radius-100.f)<.01f))return;
        key(kWheelDown,true);next(3);return;
    }
    if(t.stage==3){
        if(elapsed()-t.phase<.24)return;
        if(!need("Single fake wheel-down restores radius exactly",std::abs(duelEditor.config().botSpawnRadius-t.radius)<.01f))return;
        renderer.saveBmp((test.folder/L"f7-circle-wheel.bmp").wstring());key(VK_F7);next(4);return;
    }
    if(t.stage==4){
        if(elapsed()-t.phase<.24)return;
        if(!need("Actual second F7 switches to Fixed without deleting radius preference",editorMode()==DuelBotSpawnMode::Fixed&&std::abs(duelEditor.config().botSpawnRadius-t.radius)<.01f))return;
        key(VK_F8);next(5);return;
    }
    if(t.stage==5){
        if(elapsed()-t.phase<.24)return;
        if(!need("Actual F8 enables repeated authored point insertion",editorMode()==DuelBotSpawnMode::Points&&duelEditor.addingPoints()&&duelEditor.selected()==CustomDuelEditor::Point::Bot))return;
        bool placed=false;
        for(auto p:t.candidates)if(!nearPoint(p,t.cfg.botStart,180)&&mapPick(p)){placed=true;break;}
        if(!need("Actual map floor editor appends first finite valid point",placed&&extras().size()==1&&duelEditor.selectedExtra()==0&&validateDuelBotSpawn(duelEditor.config(),extras()[0],level.world(),level.map.fallZones).empty()))return;
        t.first=extras()[0].pos;
        if(!need("Duplicate map point refused, list remains unchanged",!mapPick(t.first)&&extras().size()==1&&!duelEditor.error().empty()))return;
        const auto* proj=mapProjection(textOf(level.name));duelEditor.pickMap({-1,-1},*proj,level.world(),level.map.fallZones);
        if(!need("Map point outside map bounds refused, no hidden replacement",!duelEditor.applyMap(level.world(),level.map.fallZones)&&extras().size()==1))return;
        // Find a real line of sight from the actual editor camera to a different floor,
        // then drive ordinary fake mouse deltas + left click to add via the 3D crosshair.
        bool target=false;Vec3 eye=duelEditor.eye();for(Vec3 p:t.candidates){
            if(nearPoint(p,t.first,180)||nearPoint(p,t.cfg.botStart,180))continue;
            Vec3 floor=p-Vec3{0,0,3};auto h=level.world().raycast(eye,floor-Vec3{0,0,20},true);
            const Vec3 at=eye+(floor-Vec3{0,0,20}-eye)*h.t;
            if(!h.found||!nearPoint(at,floor,50)||h.n.z<.65f)continue;
            t.second=p;target=true;break;
        }
        if(!need("Visible second floor from actual editor camera",target))return;
        next(6);return;
    }
    if(t.stage==6){
        if(elapsed()<2.2)return;
        const Vec3 d=t.second-Vec3{0,0,3}-duelEditor.eye();
        const float wantYaw=std::atan2(d.y,d.x),wantPitch=std::atan2(d.z,std::hypot(d.x,d.y));
        const float g=degreesPerCount(settings.sens,1,1)*.0174532925f;
        if(!need("Finite actual editor mouse sensitivity for 3D placement",std::isfinite(g)&&g>0))return;
        test.mouse=std::lround(std::remainder(wantYaw-duelEditor.yaw(),6.2831853f)/g);
        test.mouseDown=std::lround((duelEditor.pitch()-wantPitch)/g);next(7);return;
    }
    if(t.stage==7){
        if(elapsed()-t.phase<.12)return;key(VK_LBUTTON);next(8);return;
    }
    if(t.stage==8){
        if(elapsed()-t.phase<.24)return;
        if(!need("Actual 3D left-click appends second finite native floor point",extras().size()==2&&duelEditor.selectedExtra()==1&&validateDuelBotSpawn(duelEditor.config(),extras()[1],level.world(),level.map.fallZones).empty()&&nearPoint(extras()[1].pos,t.second,55)))return;
        t.second=extras()[1].pos;
        renderer.saveBmp((test.folder/L"f8-two-points.bmp").wstring());key(VK_F9);next(9);return;
    }
    if(t.stage==9){
        if(elapsed()-t.phase<.24)return;
        if(!need("Actual F9 removes selected extra, preserves other authored point",extras().size()==1&&nearPoint(extras()[0].pos,t.first,1)&&nearPoint(duelEditor.config().botStart,t.cfg.botStart,1)))return;
        key(VK_F8);next(10);return;
    }
    if(t.stage==10){
        if(elapsed()-t.phase<.24)return;
        if(!need("Second F8 stops adding without deleting existing list",!duelEditor.addingPoints()&&extras().size()==1))return;
        duelEditor.select(CustomDuelEditor::Point::Bot);key('F');next(11);return;
    }
    if(t.stage==11){
        if(elapsed()-t.phase<.24)return;
        if(!need("Actual use key cycles primary to first extra",duelEditor.selectedExtra()==0))return;
        key('F');next(12);return;
    }
    if(t.stage==12){
        if(elapsed()-t.phase<.24)return;
        if(!need("Actual use key cycles last alternate to player",duelEditor.selected()==CustomDuelEditor::Point::Player&&!duelEditor.extraSelected()))return;
        key(VK_F9);next(13);return;
    }
    if(t.stage==13){
        if(elapsed()-t.phase<.24)return;
        if(!need("F9 cannot remove protected primary/player or unselected extra",extras().size()==1&&duelEditor.ready()&&!duelEditor.error().empty()))return;
        ui.menuOpen=true;test.menu=true;next(14);return;
    }
    if(t.stage==14){
        if(elapsed()-t.phase<.18)return;renderer.saveBmp((test.folder/L"quick-controls-editor-menu.bmp").wstring());test.menu=false;
        if(!need("Actual editor apply starts same-map authored duel",applyCustomDuelEditor()&&same()&&!duelEditor.editing()))return;next(15);return;
    }
    if(t.stage==15){
        const auto* duel=dynamic_cast<const CustomDuel*>(drill.get());if(!duel||bots.list.size()!=1||!bots.list[0].alive)return;
        if(!need("Both authored valid points retained, no hidden fallback or rejected extras",duel->spawnCandidateCount()==2&&duel->invalidSpawnPointCount()==0&&duel->config().botSpawnPoints.size()==1&&same()))return;
        if(!need("Physical opponent spawned from a real authored point",nearPoint(bots.list[0].j.pos,duel->actualBotStart(),15)&&(nearPoint(duel->actualBotStart(),t.cfg.botStart,1)||nearPoint(duel->actualBotStart(),t.first,1))))return;
        finish();return;
    }
    return;
}
