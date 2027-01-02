// Test-only actual contextual MMB on authentic Ascent; no synthetic Spike/ability changes.
if(test.on&&(test.action=="manual-plant-inside"||test.action=="manual-plant-outside")){
 struct T{int stage=0,checks=0,bad=0;double at=0;Drill* match=nullptr;Vec3 before{};bool done=false,outside=false;};static T t;
 if(t.done)return;
 const auto out=test.folder/L"manual-plant.tsv";
 auto ck=[&](const char* n,bool b){++t.checks;t.bad+=!b;std::ofstream(out,std::ios::app)<<(b?"PASS":"FAIL")<<"\t"<<n<<"\t"<<elapsed()<<"\n";return b;};
 auto finish=[&](){t.done=true;std::ofstream(out,std::ios::app)<<"RESULT\t"<<(t.bad?"FAIL":"PASS")<<"\t"<<t.checks<<"\t"<<t.bad<<"\n";test.time=elapsed()+.3;};
 auto need=[&](const char* n,bool b){if(ck(n,b))return true;finish();return false;};
 auto next=[&](int n){t.stage=n;t.at=elapsed();};
 auto hold=[&](float seconds){float at=float(elapsed())+.12f;test.keys.push_back({VK_MBUTTON,at,at+seconds});};
 if(t.stage&&elapsed()-t.at>20){ck("Stage timeout",false);finish();return;}
 if(!t.stage){
  if(elapsed()<.5||!level.hasMap||!abilities)return;
  std::ofstream(out)<<"STATUS\tCHECK\tSECONDS\n";
  t.outside=test.action=="manual-plant-outside";
  if(!need("Authentic Ascent and Sova kit",level.name==L"Ascent"&&level.world().triangles()>100000&&agentInUse=="Hunter"))return;
  settings.botsShoot=0;settings.invulnerable=1;settings.endlessAbilities=0;settings.unlimitedDrillTime=0;
  settings.keys.bind(ActSpike,1,VK_MBUTTON);settings.keys.bind(ActAbilityQ,1,VK_MBUTTON);
  if(!need("Both actions simultaneously retain MMB",settings.keys.t[ActSpike][1]==VK_MBUTTON&&settings.keys.t[ActAbilityQ][1]==VK_MBUTTON))return;
  playDrill(test.folder/L"objective.drill");t.match=drill.get();
  if(!need("Actual attack drill begins without spike",drill&&drill->attacks()&&!spikeHere()))return;
  next(1);return;
 }
 if(t.stage==1){
  if(drill->holds()||!spikeView.isReady()||!abilitySlotViews[AbilityQ].isReady()||!player.onGround||!usesAbilities())return;
  t.before=player.pos;
  if(!need("Native valid site matches fixture expected context",canPlant()!=t.outside))return;
  hold(1.f);next(2);return;
 }
 if(t.stage==2){
  if(elapsed()-t.at<.7)return;
  if(t.outside){
   if(!need("Outside site MMB still opens real native Q with no objective",!spikeHere()&&defuse.since<0&&abilityInHand()&&abilities->visualSlot()==AbilityQ))return;
   renderer.saveBmp((test.folder/L"outside-ability.bmp").wstring());finish();return;
  }
  if(!need("Inside site MMB starts plant, does not cast shared Q",!spikeHere()&&defuse.planting&&defuse.since>.25f&&!abilityInHand()))return;
  if(!need("Plant roots player on original native floor",dot(player.pos-t.before,player.pos-t.before)<900))return;
  renderer.saveBmp((test.folder/L"plant-in-progress.bmp").wstring());next(3);return;
 }
 if(t.stage==3){
  if(elapsed()-t.at<.8)return;
  if(!need("Releasing before four seconds resets without any plant",!spikeHere()&&defuse.since<0&&!abilityInHand()))return;
  hold(5.2f);next(4);return;
 }
 if(t.stage==4){
  if(elapsed()-t.at<3.9)return;
  if(!need("Interrupted progress was not saved; still no spike just before four seconds",!spikeHere()&&defuse.planting&&defuse.since>3.4f&&!abilityInHand()))return;
  next(5);return;
 }
 if(t.stage==5){
  if(!spikeHere())return;
  if(!need("Four-second ordinary hold creates original friendly planted Spike",spikeHere()->ours()&&spikeHere()->state()==Spike::Planted&&drill.get()==t.match&&spikeHere()->left()>44.5f))return;
  if(!need("Plant placed at actual original grounded player location",dot(spikeHere()->pos()-t.before,spikeHere()->pos()-t.before)<900&&!abilityInHand()))return;
  renderer.saveBmp((test.folder/L"plant-complete.bmp").wstring());next(6);return;
 }
 if(t.stage==6){
  if(elapsed()-t.at<.7)return;
  if(!need("Continued physical MMB does not duplicate objective or cast shared ability",pressed[VK_MBUTTON]&&spikeHere()&&spikeHere()->ours()&&!abilityInHand()&&defuse.since<0))return;
  next(7);return;
 }
 if(t.stage==7){
  if(pressed[VK_MBUTTON]||elapsed()-t.at<.7)return;
  if(!need("Physical release clears the contextual latch",!plantedKeyUntilRelease[VK_MBUTTON]))return;
  hold(.15f);next(8);return;
 }
 if(t.stage==8){
  if(elapsed()-t.at<.8)return;
  if(!need("New physical MMB press activates the original shared ability without duplicate plant",spikeHere()&&spikeHere()->ours()&&abilityInHand()&&abilities->visualSlot()==AbilityQ))return;
  renderer.saveBmp((test.folder/L"after-plant-shared-ability.bmp").wstring());finish();return;
 }
 return;
}


