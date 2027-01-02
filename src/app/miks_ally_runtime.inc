// TEST ONLY, --test VAL_ACTION=miks-ally-runtime. No direct ability/health manipulation.
if(test.on&&test.action=="miks-ally-runtime"){
    struct T{int stage=0,checks=0,failed=0;double phase=0;float initial=0;Vec3 ally{};bool finished=false;};
    static T t;if(t.finished)return;const auto out=test.folder/L"miks-ally-runtime.tsv";
    auto check=[&](const char* label,bool ok){++t.checks;t.failed+=!ok;std::ofstream(out,std::ios::app)<<(ok?"PASS":"FAIL")<<"\t"<<label<<"\t"<<elapsed()<<"\n";return ok;};
    auto finish=[&](){t.finished=true;std::ofstream(out,std::ios::app)<<"RESULT\t"<<(t.failed?"FAIL":"PASS")<<"\t"<<t.checks<<"\t"<<t.failed<<"\n";test.time=elapsed()+.2;};
    auto need=[&](const char* label,bool ok){if(check(label,ok))return true;finish();return false;};
    auto next=[&](int stage){t.stage=stage;t.phase=elapsed();};
    auto key=[&](int k){const float at=float(elapsed())+.1f;test.keys.push_back({k,at,at+.12f});};
    auto aimAt=[&](Vec3 target){
        const Vec3 d=target-(player.pos+Vec3{0,0,player.eye});const float desiredYaw=std::atan2(d.y,d.x),desiredPitch=std::atan2(d.z,std::hypot(d.x,d.y));
        const float g=degreesPerCount(settings.sens,1,1)*.0174532925f;
        if(!std::isfinite(g)||g<=0)return false;
        test.mouse=std::lround(std::remainder(desiredYaw-yaw,6.2831853f)/g);test.mouseDown=std::lround((pitch-desiredPitch)/g);return true;
    };
    auto miks=dynamic_cast<const Miks*>(abilities.get());
    const auto allyAlive=[&](){return bots.practiceAlly&&bots.practiceAlly->exists&&bots.practiceAlly->alive;};
    if(t.stage&&elapsed()-t.phase>12){check("stage timeout",false);std::ofstream(out,std::ios::app)<<"STAGE\t"<<t.stage<<"\n";finish();return;}
    if(t.stage==0){
        if(elapsed()<3.6||!level.hasMap||!miks||!usesAbilities()||!botsActive())return;
        if(!bots.practiceAlly&&!makePracticeAlly(false)&&elapsed()<8)return;
        std::ofstream(out)<<"STATUS\tCHECK\tSECONDS\n";
        if(!need("Miks Iris native kit and Ascent real map ready",agentInUse=="Iris"&&level.name==L"Ascent"))return;
        settings.keys.bind(ActAbilityQ,0,'Q');settings.keys.bind(ActAbilityC,0,'C');settings.keys.bind(ActFire,0,VK_LBUTTON);settings.keys.bind(ActAim,0,VK_RBUTTON);
        settings.endlessAbilities=0;settings.botsShoot=0;
        if(!bots.practiceAlly){check("Native practice ally could not find valid spawn",false);finish();return;}
        if(!need("Existing native practice ally spawned alive and low-health",allyAlive()&&bots.practiceAlly->practiceFriendly&&std::abs(bots.practiceAlly->life-30.f)<.01f))return;
        t.ally=bots.practiceAlly->j.pos;t.initial=bots.practiceAlly->life;
        if(!need("Ordinary mouse input can aim at actual native ally",aimAt(t.ally+Vec3{0,0,125})))return;next(1);return;
    }
    if(!allyAlive()||!miks){check("Native ally and Miks remain alive/loaded",false);finish();return;}
    if(t.stage==1){if(elapsed()-t.phase<.18)return;key('Q');next(2);return;}
    if(t.stage==2){
        if(elapsed()-t.phase<.75)return;
        if(!need("Actual Q input equips Harmonize and resolves allied aim target",miks->visualSlot()==AbilityQ&&miks->targetedAlly().has_value()&&miks->slots[AbilityQ].charges==1))return;
        renderer.saveBmp((test.folder/L"Q-ally-target.bmp").wstring());key(VK_LBUTTON);next(3);return;
    }
    if(t.stage==3){
        if(elapsed()-t.phase<.36)return;
        if(!need("Actual fire input casts Q on ally, starts native stim and consumes charge",miks->stimAlly()==1&&miks->stimRemaining()>6.5f&&miks->slots[AbilityQ].charges==0))return;
        if(!need("Harmonize is combat stim, not healing (ally HP unchanged)",std::abs(bots.practiceAlly->life-t.initial)<.01f))return;
        if(!need("Actual ally buff effect follows native allied bot",std::any_of(miks->thrown.begin(),miks->thrown.end(),[&](const Thrown& t){return t.id==1&&dot(t.pos-(bots.practiceAlly->j.pos+Vec3{0,0,100}),t.pos-(bots.practiceAlly->j.pos+Vec3{0,0,100}))<4;})))return;
        renderer.saveBmp((test.folder/L"Q-ally-buff.bmp").wstring());
        if(!need("Ordinary mouse input aims at ally floor for real healing device",aimAt(t.ally-Vec3{0,0,2})))return;next(4);return;
    }
    if(t.stage==4){if(elapsed()-t.phase<.45)return;key('C');next(5);return;}
    if(t.stage==5){
        if(elapsed()-t.phase<.75)return;
        if(!need("Actual C input equips M-Pulse",miks->visualSlot()==AbilityC&&miks->slots[AbilityC].charges>=1))return;
        key(VK_RBUTTON);next(6);return;
    }
    if(t.stage==6){
        if(elapsed()-t.phase<.55)return;
        if(!need("Actual alt-fire toggles native healing output",miks->healMode()&&miks->visualSlot()==AbilityC))return;
        renderer.saveBmp((test.folder/L"C-heal-equipped.bmp").wstring());key(VK_LBUTTON);next(7);return;
    }
    if(t.stage==7){
        const auto devices=miks->utilityTargets();if(devices.empty())return;
        if(!need("Actual C throw creates native physical healing device within ally range",miks->slots[AbilityC].charges==1&&std::any_of(devices.begin(),devices.end(),[&](auto d){return std::sqrt(dot(d.pos-t.ally,d.pos-t.ally))<=550.f;})))return;
        renderer.saveBmp((test.folder/L"C-ally-heal-device.bmp").wstring());next(8);return;
    }
    if(t.stage==8){
        if(bots.practiceAlly->life<=t.initial+1)return;
        if(!need("Actual App ability routing raises native low-health ally HP",bots.practiceAlly->life>t.initial&&bots.practiceAlly->life<=100.f))return;
        std::ofstream(out,std::ios::app)<<"HP\t"<<t.initial<<"\t"<<bots.practiceAlly->life<<"\n";renderer.saveBmp((test.folder/L"C-ally-healing.bmp").wstring());next(9);return;
    }
    if(t.stage==9){
        if(!miks->utilityTargets().empty())return;
        if(!need("Native device expires; actual ally health reaches 100 without overheal",bots.practiceAlly->life>=99.9f&&bots.practiceAlly->life<=100.f))return;
        std::ofstream(out,std::ios::app)<<"FINAL_HP\t"<<bots.practiceAlly->life<<"\n";renderer.saveBmp((test.folder/L"C-ally-healed.bmp").wstring());
        bots.practiceAlly.reset();finish();return;
    }
    return;
}
