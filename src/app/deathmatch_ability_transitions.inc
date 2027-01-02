// TEST ONLY. Native key input plus deterministic test hostile damage via App::suffer,
// not a substitute for general multiplayer or animation parity.
if(test.on&&test.action=="deathmatch-ability-transitions"){
 struct T{int stage=0,checks=0,bad=0,deathCount=0;double at=0;Deathmatch* dm=nullptr;Vec3 anchor{};bool done=false,phoenix=false;};static T t;if(t.done)return;
 const auto report=test.folder/L"deathmatch-ability-transitions.tsv";
 auto next=[&](int s){t.stage=s;t.at=elapsed();};
 auto check=[&](const char* msg,bool yes){++t.checks;t.bad+=!yes;std::ofstream(report,std::ios::app)<<(yes?"PASS":"FAIL")<<"\t"<<msg<<"\t"<<elapsed()<<"\n";return yes;};
 auto finish=[&](){t.done=true;std::ofstream(report,std::ios::app)<<"RESULT\t"<<(t.bad?"FAIL":"PASS")<<"\t"<<t.checks<<"\t"<<t.bad<<"\n";test.time=elapsed()+.2;};
 auto need=[&](const char* msg,bool yes){if(check(msg,yes))return true;finish();return false;};
 auto key=[&](int k){float at=float(elapsed())+.1f;test.keys.push_back({k,at,at+.12f});};
 const auto injure=[&](){t.dm->usedAbility();BotShot b;b.from=player.pos+Vec3{200,0,165};b.dir={-1,0,0};b.dist=200;b.damage=999;b.who=0;b.foe=Bot::kPlayer;b.region=Body;bots.shots.push_back(b);suffer(camera.eye);};
 if(t.stage&&elapsed()-t.at>20){check("Stage timeout",false);finish();return;}
 if(t.stage==0){
  if(elapsed()<.5||!level.hasMap||!deathmatch()||!abilities)return;
  std::ofstream(report)<<"STATUS\tCHECK\tSECONDS\n";t.dm=deathmatch();t.phoenix=agentInUse=="Phoenix";
  if(!need("Requested native Phoenix or Clove kit",t.phoenix||agentInUse=="Smonk"))return;
  settings.deathmatchBotsShoot=0;settings.deathmatchInvulnerable=0;settings.deathmatchEndlessAbilities=0;settings.deathmatchAbilities=0;settings.keys.bind(ActUltimate,0,'X');
  t.dm->skipCountdown();if(!need("Existing FFA native kits enabled",setDeathmatchAbilities(true)&&usesAbilities()))return;
  t.deathCount=t.dm->fighter(0).deaths;next(1);return;
 }
 if(t.stage==1){
  if(elapsed()-t.at<.5||!abilities->slots[AbilityX].ready)return;
  t.anchor=player.pos;
  if(t.phoenix){key('X');next(2);}else{injure();next(3);}return;
 }
 if(t.stage==2){
  if(elapsed()-t.at<1.3||!abilities->ultimate.active)return;
  if(!need("Actual Phoenix X is active and disable rejected without losing state",deathmatchAbilityTransition()&&!setDeathmatchAbilities(false)&&usesAbilities()&&abilities->ultimate.active&&deathmatch()==t.dm))return;
  injure();next(4);return;
 }
 if(t.stage==3){
  if(elapsed()-t.at<.15)return;
  if(!need("Actual Clove lethal interception keeps original FFA life provisional",life==1&&t.dm->fighter(0).deaths==t.deathCount&&!t.dm->isDown()&&abilities->returnImmune()))return;
  if(!need("Disabling Clove skills during pending revive is prevented",deathmatchAbilityTransition()&&!setDeathmatchAbilities(false)&&usesAbilities()))return;
  key('X');next(5);return;
 }
 if(t.stage==4){
  if(elapsed()-t.at<.15)return;
  if(!need("Phoenix temporary kill starts native return without FFA death",t.dm->fighter(0).deaths==t.deathCount&&!t.dm->isDown()&&life>0&&deathmatchAbilityTransition()))return;
  if(!need("Disable is rejected through Phoenix return animation",!setDeathmatchAbilities(false)))return;
  next(6);return;
 }
 if(t.stage==5){
  if(elapsed()-t.at<1.8)return;
  if(!need("Ordinary Clove X really enters native resurrection",abilities->ultimate.active&&deathmatchAbilityTransition()&&!setDeathmatchAbilities(false)&&!t.dm->isDown()))return;
  next(7);return;
 }
 if(t.stage==6){
  if(deathmatchAbilityTransition())return;
  if(!need("Native Phoenix returns to anchor and restores armor without death",life>50&&std::hypot(player.pos.x-t.anchor.x,player.pos.y-t.anchor.y)<200.f&&t.dm->fighter(0).deaths==t.deathCount))return;
  if(!need("Disable becomes available only after completed return",setDeathmatchAbilities(false)&&!usesAbilities()&&deathmatch()==t.dm))return;
  finish();return;
 }
 if(t.stage==7){
  if(!t.dm->isDown())return;
  if(!need("Failed native Clove resurrection becomes one real FFA death",t.dm->fighter(0).deaths==t.deathCount+1&&deathmatch()==t.dm))return;
  next(8);return;
 }
 if(t.stage==8){
  if(t.dm->isDown()||life<=0)return;
  if(!need("Clove failed resurrection uses standard FFA respawn",t.dm->fighter(0).deaths==t.deathCount+1&&deathmatch()==t.dm&&setDeathmatchAbilities(false)&&!usesAbilities()))return;
  finish();return;
 }
 return;
}
