// TEST ONLY: run from App::testSequence when explicitly requested.
if(test.on&&test.action=="deathmatch-cheats-combined"){
 struct T{int stage=0,checks=0,bad=0;double at=0;Deathmatch* dm=nullptr;const World* world=nullptr;float z=0,clock=0;int deaths=0,kills=0,mag=0;long shots=0;Vec3 dashStart{};std::vector<Vec3> spawn;float maxRise=0,maxDash=0;bool done=false;};
 static T t;if(t.done)return;const auto report=test.folder/L"deathmatch-cheats-combined.tsv";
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
  settings.keys.bind(ActAbilityQ,0,'Q');settings.keys.bind(ActAbilityE,0,'E');settings.keys.bind(ActFire,0,VK_LBUTTON);settings.deathmatchBotsShoot=0;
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
  t.z=player.pos.z;t.maxRise=0;key('Q');next(3);return;
 }
 if(t.stage==3){
  t.maxRise=std::max(t.maxRise,player.pos.z-t.z);if(elapsed()-t.at<.55)return;
  if(!need("Ordinary Q uses actual Jett Updraft and consumes charge",abilities->slots[AbilityQ].charges==0&&t.maxRise>50.f&&same()))return;
  next(30);return;
 }
 if(t.stage==30){
  if(elapsed()-t.at<.6||!player.onGround||abilityInHand())return;
  // Choose a physically clear direction, not a fabricated teleport or injected ability.
  const auto& world=level.world();float best=0,bestYaw=yaw;
  for(int i=0;i<32;++i){float a=float(i)*6.28318531f/32;Vec3 d{std::cos(a),std::sin(a),0};float clear=0;
   for(float cm=100;cm<=900;cm+=100){Vec3 dest=player.pos+d*cm;auto ground=world.raycast(dest+Vec3{0,0,100},dest-Vec3{0,0,180},true);
    if(!ground.found||ground.n.z<.55f||!world.sees(player.pos+Vec3{0,0,80},dest+Vec3{0,0,80})||!world.sees(player.pos+Vec3{0,0,155},dest+Vec3{0,0,155}))break;clear=cm;}
   if(clear>best){best=clear;bestYaw=a;}}
  if(!need("Current native FFA terrain has a direction for Tailwind",best>=200))return;
  yaw=bestYaw;pitch=0;key('E');next(31);return;
 }
 if(t.stage==31){
  if(elapsed()-t.at<1.4)return;
  if(!need("Ordinary E primes real Tailwind and spends its charge",abilities->timer.whole>0&&abilities->slots[AbilityE].charges==0&&same()))return;
  t.dashStart=player.pos;t.maxDash=0;key('E');next(32);return;
 }
 if(t.stage==32){
  t.maxDash=std::max(t.maxDash,std::hypot(player.pos.x-t.dashStart.x,player.pos.y-t.dashStart.y));
  if(elapsed()-t.at<.6)return;
  if(!need("Second E activates actual collision-limited Tailwind movement",t.maxDash>100.f&&same()&&abilities->slots[AbilityE].charges==0))return;
  settings.deathmatchEndlessAbilities=1;next(33);return;
 }
 if(t.stage==33){
  if(elapsed()-t.at<.5||!player.onGround||abilityInHand())return;
  if(!need("Infinite abilities restores spent native Q/E charges without replacing the kit",abilities->endless&&abilities->slots[AbilityQ].charges==1&&abilities->slots[AbilityE].charges==1))return;
  key('Q');next(34);return;
 }
 if(t.stage==34){
  if(elapsed()-t.at<.5)return;
  if(!need("Ordinary Q with infinite abilities stays charged",abilities->slots[AbilityQ].charges==1&&abilities->endless))return;
  settings.deathmatchEndlessAbilities=0;
  if(!need("Turning off abilities clears kit use without match reset",setDeathmatchAbilities(false)&&!usesAbilities()&&!abilityInHand()&&same()))return;
  settings.deathmatchAmmo=2;settings.deathmatchInvulnerable=1;settings.deathmatchUnlimitedTime=1;
  settings.botsRank=0;next(35);return;
 }
 if(t.stage==35){
  if(elapsed()-t.at<.6||!weapon.ready()||!player.onGround)return;
  if(!need("AI rule retains Iron tactics and 13 FFA bots despite disabled player skills",bots.rules.tacticsRank==0&&bots.rules.everyone&&bots.rules.living==13&&!bots.rules.shootBack))return;
  t.spawn.clear();for(const auto& b:bots.list)t.spawn.push_back(b.j.pos);
  settings.botsRank=8;next(36);return;
 }
 if(t.stage==36){
  if(elapsed()-t.at<1.4)return;float total=0;for(size_t i=0;i<std::min(t.spawn.size(),bots.list.size());++i)if(bots.list[i].alive)total+=std::hypot(bots.list[i].j.pos.x-t.spawn[i].x,bots.list[i].j.pos.y-t.spawn[i].y);
  if(!need("Radiant tactics update in existing FFA and bots still navigate with fire disabled",bots.rules.tacticsRank==8&&bots.rules.everyone&&total>10&&same()))return;
  pitch=1.4f;t.mag=weapon.bullets;t.shots=weapon.shots;key(VK_LBUTTON);next(37);return;
 }
 if(t.stage==37){
  if(elapsed()-t.at<.45)return;
  if(!need("Normal DM ammo spends real weapon bullets on ordinary click",weapon.shots>t.shots&&weapon.bullets<t.mag&&!weapon.infiniteReserve))return;
  settings.deathmatchAmmo=1;next(38);return;
 }
 if(t.stage==38){
  if(elapsed()-t.at<.35)return;
  if(!need("Reserve-only cheat enables native reserve without filling magazine",weapon.infiniteReserve&&weapon.bullets<t.mag))return;
  settings.deathmatchAmmo=0;next(39);return;
 }
 if(t.stage==39){
  if(elapsed()-t.at<.45)return;
  if(!need("Infinite magazine cheat fills the actual weapon",weapon.infiniteReserve&&weapon.bullets==weapon.num().magazine))return;
  t.shots=weapon.shots;key(VK_LBUTTON);next(40);return;
 }
 if(t.stage==40){
  if(elapsed()-t.at<.45)return;
  if(!need("Actual firing with infinite ammo keeps magazine full",weapon.shots>t.shots&&weapon.bullets==weapon.num().magazine))return;
  next(4);return;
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


