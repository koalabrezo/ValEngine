// Cooked Terra Beam actor: two original solid-white minimap rectangles tinted (1,0,0,.6), not a fake 3D beam.
static void waylayWarningMinimap(GameHud& hud,const MapProjection& map,const Waylay& way,Vec3 player){
    const auto cells=way.xWarningFootprints();if(cells.empty())return;
    auto& art=hud.art;const float size=300.f,u=art.unit();const ImVec2 at{22,22};
    const auto* pic=art.find("minimap:"+std::string(map.name));if(!pic)return;
    art.rect(at,{size,size},{0,0,0,.45f});art.image(pic,at,{size,size},{1,1,1,.93f});
    auto point=[&](Vec3 p){const auto uv=map.project(p);return ImVec2{(at.x+uv.u*size)*u,(at.y+uv.v*size)*u};};
    auto* draw=art.list();draw->PushClipRect({at.x*u,at.y*u},{(at.x+size)*u,(at.y+size)*u},true);
    const auto red=HudColor{1,0,0,.6f}.packed();
    for(const auto& c:cells){const Vec3 forward=c.direction*c.halfLength,side=Vec3{-c.direction.y,c.direction.x,0}*c.halfWidth;
        const ImVec2 q[]={point(c.center-forward-side),point(c.center+forward-side),point(c.center+forward+side),point(c.center-forward+side)};
        draw->AddQuadFilled(q[0],q[1],q[2],q[3],red);
    }
    const auto me=map.project(player);art.image(art.find("face:Terra"),{at.x+me.u*size-8,at.y+me.v*size-8},{16,16},{1,1,1,1});
    draw->PopClipRect();
}
