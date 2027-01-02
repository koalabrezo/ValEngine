#include <cmath>
// Thorne cooked targeting component follows the world wall preview; it is not an interactive tactical map.
// Draw exact valid segment footprints on the original map texture, leaving gaps for rejected cells.
static void sagePreviewMinimap(GameHud& hud,const MapProjection& map,const Sage& sage,Vec3 player){
    const auto& cells=sage.previewCells();if(cells.empty())return;
    auto& art=hud.art;const float size=300.f,u=art.unit();const ImVec2 at{22,22};
    const auto* pic=art.find("minimap:"+std::string(map.name));if(!pic)return;
    art.rect(at,{size,size},{0,0,0,.45f});art.image(pic,at,{size,size},{1,1,1,.93f});
    auto point=[&](Vec3 p){const auto uv=map.project(p);return ImVec2{(at.x+uv.u*size)*u,(at.y+uv.v*size)*u};};
    auto* draw=art.list();draw->PushClipRect({at.x*u,at.y*u},{(at.x+size)*u,(at.y+size)*u},true);
    const auto fill=HudColor{.16f,.96f,.85f,.55f}.packed(),edge=HudColor{.55f,1.f,.95f,.85f}.packed();
    for(const auto& cell:cells){
        const Vec3 along=cell.along*(Sage::barrierSegmentLength*.5f),side=Vec3{cell.along.y,-cell.along.x,0}*Sage::barrierHalfWidth;
        ImVec2 q[]{point(cell.center-along-side),point(cell.center+along-side),point(cell.center+along+side),point(cell.center-along+side)};
        draw->AddQuadFilled(q[0],q[1],q[2],q[3],fill);draw->AddPolyline(q,4,edge,ImDrawFlags_Closed,1.f*u);
    }
    const auto me=map.project(player);art.image(art.find("face:Thorne"),{at.x+me.u*size-8,at.y+me.v*size-8},{16,16},{1,1,1,1});
    draw->PopClipRect();
}
