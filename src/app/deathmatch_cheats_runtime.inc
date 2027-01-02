// TEST ONLY: run from App::testSequence when explicitly requested.
if(test.on&&test.action=="deathmatch-cheats-runtime"){
 struct T{int stage=0,checks=0,bad=0;double at=0;Deathmatch* dm=nullptr;const World* world=nullptr;float z=0,clock=0;int deaths=0,kills=0;bool done=false;};
 static T t;if(t.done)return;const auto report=test.folder/L"deathmatch-cheats-runtime.tsv";
 auto next=[&](int step){t.stage=step;t.at=elapsed();};
 auto check=[&](const char* label,bool pass){++t.checks;t.bad+=!pass;std::ofstream(report,std::ios::app)<<(pass?"PASS":"FAIL")<<"\t"<<label<<"\t"<<elapsed()<<"\n";return pass;};
 auto finish=[&](){t.done=true;std::ofstream(report,std::ios::app)<<"RESULT\t"<<(t.bad?"FAIL":"PASS")<<"\t"<<t.checks<<"\t"<<t.bad<<"\n";test.time=elapsed()+.2;};
 auto need=[&](const char* label,bool pass){if(check(label,pass))return true;finish();return false;};
 auto same=[&](){return deathmatch()==t.dm && &level.world()==t.world;};
 auto key=[&](int k){const float at=float(elapsed())+.1f;test.keys.push_back({k,at,at+.12f});};
 if(t.stage&&elapsed()-t.at>9.5){check("Stage timed out",false);finish();return;}
 if(t.stage==0){
  if(elapsed()<.5||!level.hasMap||!deathmatch()||!abilities)return;
  std::ofstream(report)<<"STATUS\tCHECK\tSECONDS\n";t.dm=deathmatch();t.world=&level.world();
  if(!need("Real Ascent FFA match loaded",level.name==L"Ascent"&&level.world().triangles()>100000&&bots.rules.everyone&&bots.rules.living==13))return;
  settings.drillAmmo=0;settings.endlessAbilities=1;settings.invulnerable=1;settings.botsShoot=0;
  settings.deathmatchAbilities=0;settings.deathmatchEndlessAbilities=0;settings.deathmatchInvulnerable=0;settings.deathmatchAmmo=2;settings.deathmatchUnlimitedTime=0;
  settings.keys.bind(ActAbilityQ,0,'Q');settings.deathmatchBotsShoot=0;
  if(!need("Vanilla DM ignores global training cheats and disables abilities",!usesAbilities()&&!practiceInvulnerable()))return;
  t.dm->skipCountdown();key('Q');next(1);return;
 }
 if(t.stage==1){
  if(elapsed()-t.at<.45)return;
  if(!need("Ordinary Q input remains disabled in vanilla DM",same()&&!usesAbilities()&&!abilityInHand()))return;
  if(!need("Toggle enables native ability processing without reloading FFA",setDeathmatchAbilities(true)&&usesAbilities()&&same()))return;
  ui.shopOpen=false;next(2);return;
 }
 if(t.stage==2){
  if(elapsed()-t.at<.45||abilities->slots[AbilityQ].charges<1)return;
  if(!need("Native Jett ability kit loaded in FFA",agentInUse=="Wushu"&&abilityView.isReady()))return;
  t.z=player.pos.z;key('Q');next(3);return;
 }
 if(t.stage==3){
  if(elapsed()-t.at<.38)return;
  if(!need("Ordinary Q uses actual Jett Updraft and consumes charge",abilities->slots[AbilityQ].charges==0&&player.pos.z>t.z+50.f&&same()))return;
  if(!need("Turning off abilities clears kit use without match reset",setDeathmatchAbilities(false)&&!usesAbilities()&&!abilityInHand()&&same()))return;
  settings.deathmatchAmmo=0;settings.deathmatchInvulnerable=1;settings.deathmatchUnlimitedTime=1;next(4);return;
 }
 if(t.stage==4){
  if(elapsed()-t.at<.35)return;
  if(!need("Invulnerability uses DM-specific value",practiceInvulnerable()))return;
  t.clock=*t.dm->clock();next(5);return;
 }
 if(t.stage==5){
  if(elapsed()-t.at<.35)return;
  if(!need("Unlimited timer freezes standard countdown",std::abs(*t.dm->clock()-t.clock)<.001f&&same()))return;
  settings.deathmatchUnlimitedTime=0;settings.deathmatchAmmo=2;settings.deathmatchInvulnerable=0;next(6);return;
 }
 if(t.stage==6){
  if(elapsed()-t.at<.5)return;
  if(!need("Timer resumes and global invulnerability remains isolated",*t.dm->clock()<t.clock&&!practiceInvulnerable()&&same()))return;
  t.kills=t.dm->fighter(0).kills;
  size_t victim=0;for(;victim<bots.list.size();++victim)if(bots.list[victim].exists&&bots.list[victim].alive&&bots.list[victim].safe<=0)break;
  if(victim==bots.list.size())return;
  const auto hit=bots.abilityDamage(victim,999.f,player.pos);
  if(!need("Native offline ability-damage API credits FFA score",hit.killed&&t.dm->fighter(0).kills==t.kills+1))return;
  t.deaths=t.dm->fighter(0).deaths;life=0;die(Body,{-1,0,0});next(7);return;
 }
 if(t.stage==7){
  if(elapsed()-t.at<.15)return;
  if(!need("Player death is handled by existing FFA lifecycle",t.dm->isDown()&&t.dm->fighter(0).deaths==t.deaths+1&&same()))return;
  next(8);return;
 }
 if(t.stage==8){
  if(t.dm->isDown()||life<=0)return;
  if(!need("Automatic respawn retains match and score",same()&&t.dm->fighter(0).kills==t.kills+1&&life>0))return;
  test.menu=true;ui.menuOpen=true;page=CheatsPage;next(9);return;
 }
 if(t.stage==9){
  if(elapsed()-t.at<.25)return;
  if(!need("Existing Cheats page is open while FFA remains active",ui.menuOpen&&page==CheatsPage&&same()))return;
  renderer.saveBmp((test.folder/L"deathmatch-cheats-menu.bmp").wstring());test.menu=false;ui.menuOpen=false;finish();return;
 }
 return;
}

