#include "game/abilities/sage.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
int main(){
 int bad=0;auto check=[&](const char* n,bool pass){std::printf("%s %s\n",pass?"ok":"FAIL",n);bad+=!pass;};
 World full;full.add({{-1000,-1000,-50},{1800,1000,0}});full.prepare();
 World partial;partial.add({{-1000,-200,-50},{1800,200,0}});partial.prepare();
 World gap;gap.add({{-1000,-1000,-50},{1800,1000,0}});gap.add({{500,-190,0},{660,-70,300}});gap.prepare();
 World empty;empty.add({{-200,-200,-50},{100,200,0}});empty.prepare();
 Player p;p.pos={0,0,1};p.onGround=true;AbilityInput in;in.eye={0,0,160};in.look={1,0,-.25f};
 Sage kit;
 auto run=[&](const World& w,float secs){for(int i=0;i<int(std::lround(secs/kStep));++i){kit.step(in,p,w,kStep);in.clicked={};}};
 auto preview=[&](){std::vector<Thrown> out;for(const auto& t:kit.thrown)if(t.worldAnim=="sagePreview")out.push_back(t);return out;};
 auto event=[&](const char* n,int id){return std::any_of(kit.events.begin(),kit.events.end(),[&](const auto& e){return e.name==n&&e.id==id;});};
 auto approx=[](float a,float b){return std::abs(a-b)<.001f;};
 in.clicked[AbilityC]=true;run(full,1.f);auto models=preview();
 check("Four valid segments retain original full projection",kit.previewCells().size()==4&&models.size()==1&&approx(models[0].worldStretch.y,1.6f)&&approx(models[0].worldStretch.x,.57f));
 check("Full preview starts one original particle effect",event("C.preview",99004));
 kit.events.clear();run(partial,.03f);models=preview();
 check("Two valid middle segments show only a two-segment projection",kit.previewCells().size()==2&&kit.previewCells()[0].index==1&&kit.previewCells()[1].index==2&&models.size()==1&&approx(models[0].worldStretch.y,.8f));
 check("Replaced run ends old slot and starts new one",event("C.previewEnd",99004)&&event("C.preview",99005));
 kit.events.clear();run(gap,.03f);models=preview();printf("gap cells:");for(auto c:kit.previewCells())printf(" %d",c.index);printf("; runs:");for(auto m:models)printf(" %d:%.2f",m.id,m.worldStretch.y);printf("\n");
 check("One obstructed segment creates two non-bridging projection runs",kit.previewCells().size()==3&&kit.previewCells()[0].index==0&&kit.previewCells()[1].index==2&&kit.previewCells()[2].index==3&&models.size()==2&&approx(models[0].worldStretch.y,.4f)&&approx(models[1].worldStretch.y,.8f));
 check("Unique active particle slots for disjoint runs",models.size()==2&&models[0].id%4!=models[1].id%4);
 auto previous=kit.previewCells();kit.events.clear();in.fire=true;run(gap,.03f);in.fire=false;
 check("Cast uses exactly same valid cells and no invalid segment",previous.size()==kit.solidWalls.size()&&kit.solidWalls.size()==3);
 bool all=true;for(const auto& b:previous){bool found=false;for(const auto& wall:kit.solidWalls){auto d=wall.center-b.center;found|=dot(d,d)<1.f;}all&=found;}
 check("Every minimap preview footprint matches a placed native wall center",all);
 check("Cast empties preview and ends both particle slots",preview().empty()&&kit.previewCells().empty()&&event("C.previewEnd",99004)&&event("C.previewEnd",99006));
 kit.refill();in.clicked[AbilityC]=true;run(full,1);kit.events.clear();run(empty,.03f);
 check("Invalid target removes all preview without consuming charge",preview().empty()&&kit.previewCells().empty()&&kit.slots[AbilityC].charges==1&&event("C.previewEnd",99004));
 in.fire=true;run(empty,.03f);in.fire=false;check("Invalid target cannot cast a wall",kit.solidWalls.empty()&&kit.slots[AbilityC].charges==1);run(full,.03f);
 check("Valid preview recovers when aim returns",kit.previewCells().size()==4&&preview().size()==1);
 in.burst=true;run(full,.03f);in.burst=false;check("Right-click rotates exact footprint axis",kit.previewCells().size()==4&&std::abs(kit.previewCells()[0].along.x)>.99f&&std::abs(kit.previewCells()[0].along.y)<.01f);
 kit.events.clear();kit.refill();check("Refill emits preview end and clears all cells",kit.previewCells().empty()&&preview().empty()&&event("C.previewEnd",99004));
 printf("%d failures\n",bad);return bad?1:0;
}
