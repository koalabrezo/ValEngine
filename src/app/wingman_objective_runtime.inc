// Test-only: actual Gekko Q + ALT input in authentic Ascent, ordinary App/Drill objective path.
if(test.on&&test.action=="wingman-objective"){
 struct T{int stage=0,checks=0,bad=0;double at=0;const World* world=nullptr;Drill* match=nullptr;Vec3 before{},target{};bool done=false,defense=false,sawWing=false;float progress=0;};
 static T t;if(t.done)return;const auto out=test.folder/L"wingman-objective.tsv";
 auto ck=[&](const char* n,bool b){++t.checks;t.bad+=!b;std::ofstream(out,std::ios::app)<<(b?"PASS":"FAIL")<<"\t"<<n<<"\t"<<elapsed()<<"\n";return b;};
 auto finish=[&](){t.done=true;std::ofstream(out,std::ios::app)<<"RESULT\t"<<(t.bad?"FAIL":"PASS")<<"\t"<<t.checks<<"\t"<<t.bad<<"\n";test.time=elapsed()+.3;};
 auto need=[&](const char*n,bool b){if(ck(n,b))return true;finish();return false;};
 auto next=[&](int n){t.stage=n;t.at=elapsed();};auto key=[&](int k){float when=float(elapsed())+.1f;test.keys.push_back({k,when,when+.12f});};
 auto same=[&](){return drill.get()==t.match&&&level.world()==t.world;};
 if(t.stage&&elapsed()-t.at>20){ck("Stage timeout",false);finish();return;}
 if(!t.stage){
  if(elapsed()<.5||!level.hasMap||!abilities)return;
  std::ofstream(out)<<"STATUS\tCHECK\tSECONDS\n";
  if(!need("Real Ascent map and Gekko native kit",level.name==L"Ascent"&&level.world().triangles()>100000&&agentInUse=="AggroBot"))return;
  DrillPlan plan;if(!need("Read dedicated native objective fixture",loadPlan(plan,test.folder/L"objective.drill")&&plan.map=="Ascent"))return;
  t.defense=plan.defense;t.target=plan.spike?plan.spike->pos:Vec3{6100,-7200,500};
  settings.botsShoot=0;settings.invulnerable=1;settings.endlessAbilities=0;settings.unlimitedDrillTime=0;
  settings.keys.bind(ActAbilityQ,0,'Q');settings.keys.bind(ActAim,0,VK_RBUTTON);
  playDrill(test.folder/L"objective.drill");t.match=drill.get();t.world=&level.world();
  if(!need("Real AttackDrill or DefenseDrill selected",drill&&!editor&&drill->attacks()!=t.defense&&(t.defense?spikeHere()!=nullptr:spikeHere()==nullptr)))return;
  next(1);return;
 }
 if(t.stage==1){
  if(drill->holds()||!spikeView.isReady()||!abilitySlotViews[AbilityQ].isReady()||!player.onGround||!usesAbilities())return;
  t.before=player.pos;Vec3 eye=player.pos+Vec3{0,0,player.eye};Vec3 d=t.target+Vec3{0,0,t.defense?44.f:0.f}-eye;
  yaw=std::atan2(d.y,d.x);pitch=std::atan2(d.z,std::hypot(d.x,d.y));const auto map=std::filesystem::path(options.map).stem().string();const auto sites=spikeView.sites(map);
  if(!need("Original Spike asset contains the actual plant target",std::any_of(sites.begin(),sites.end(),[&](const BombSite& b){return b.holds(t.target);})&&same()))return;
  if(!need("Remote start outside direct defuse range",std::hypot(d.x,d.y)>Spike::kReach+100.f&&(!t.defense||!canDefuse())))return;
  key('Q');next(2);return;
 }
 if(t.stage==2){
  if(elapsed()-t.at<1.05)return;
  auto shown=std::find_if(abilities->thrown.begin(),abilities->thrown.end(),[](const Thrown& o){return o.id==-997;});
  if(!need("Native Q and genuine spike target produce objective preview",abilityInHand()&&shown!=abilities->thrown.end()&&dot(shown->pos-t.target,shown->pos-t.target)<100.f))return;
  renderer.saveBmp((test.folder/L"wingman-objective-preview.bmp").wstring());
  key(VK_RBUTTON);next(3);return;
 }
 if(t.stage==3){
  if(!same()){need("Objective stays in same drill and map",false);return;}
  t.sawWing|=!abilities->utilityTargets().empty();
  if(t.defense){
   const auto* s=spikeHere();if(!s){need("Existing spike remains",false);return;}
   if(s->holder()==Spike::kWingman&&s->progress()>t.progress){t.progress=s->progress();if(t.progress>2&&t.progress<2.05)renderer.saveBmp((test.folder/L"wingman-defuse-progress.bmp").wstring());}
   if(s->state()!=Spike::Defused)return;
   if(!need("Actual Spike was continuously held by Wingman through 7s",t.sawWing&&t.progress>=6.9f&&s->holder()==Spike::kWingman&&s->progress()>=7))return;
   if(!need("Real DefenseDrill awarded final DEFUSED objective win",drill->score()&&drill->score()->first==1&&drill->score()->second==0))return;
  }else{
   const auto* s=spikeHere();if(!s)return;
   if(!need("Actual Wingman creates friendly native Spike at intended site after timed work",t.sawWing&&s->ours()&&s->state()==Spike::Planted&&dot(s->pos()-t.target,s->pos()-t.target)<100.f&&elapsed()-t.at>3.5))return;
   if(!need("Native AttackDrill reads live fuse from genuine newly planted objective",drill->clock()&&*drill->clock()>43.f&&*drill->clock()<=45.f))return;
  }
  if(!need("Normal player did not manually reach or defuse objective",std::hypot(player.pos.x-t.before.x,player.pos.y-t.before.y)<40.f&&defuse.since<0&&abilities->slots[AbilityQ].charges==0))return;
  renderer.saveBmp((test.folder/L"wingman-objective-complete.bmp").wstring());finish();return;
 }
 return;
}
