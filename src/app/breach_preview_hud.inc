// Isolated renderer fragment: copy to src/app/breach_preview_hud.inc and include in hud.cpp.
// Uses original authored map texture; minimap footprint is red (1,0,0,.6) as in the local UE widgets.
static void breachPreviewMinimap(GameHud& hud,const MapProjection& map,const Breach& breach,Vec3 player){
    auto cells=breach.previewCells();
    if(cells.empty())return;
    auto& art=hud.art;const float size=300.f,u=art.unit();
    const ImVec2 at{22,22};
    const auto* picture=art.find("minimap:"+std::string(map.name));
    if(!picture)return;
    art.rect(at,{size,size},{0,0,0,.45f});
    art.image(picture,at,{size,size},{1,1,1,.93f});
    auto point=[&](Vec3 p){const auto m=map.project(p);return ImVec2{(at.x+m.u*size)*u,(at.y+m.v*size)*u};};
    auto* draw=art.list();
    draw->PushClipRect({at.x*u,at.y*u},{(at.x+size)*u,(at.y+size)*u},true);
    const ImU32 red=HudColor{1,0,0,.6f}.packed();
    for(const auto& cell:cells){
        const Vec3 side{-cell.direction.y,cell.direction.x,0};
        const Vec3 forward=cell.direction*cell.halfLength,lateral=side*cell.halfWidth;
        const ImVec2 q[]={point(cell.center-forward-lateral),point(cell.center+forward-lateral),point(cell.center+forward+lateral),point(cell.center-forward+lateral)};
        draw->AddQuadFilled(q[0],q[1],q[2],q[3],red);
    }
    const auto me=map.project(player);
    art.image(art.find("face:Breach"),{at.x+me.u*size-8,at.y+me.v*size-8},{16,16},{1,1,1,1});
    draw->PopClipRect();
}

