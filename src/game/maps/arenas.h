#pragma once
#include "engine/physics/collision.h"
#include <string_view>
#include <vector>

// The same footprints drive the map preview, the solids and the bot's navigation.
namespace Arenas {
    struct Cover { float x,y,w,d,h; };
    struct Layout {
        const wchar_t* file;
        const char* title;
        const char* description;
        Vec3 accent;
        float half,side;
        std::vector<Cover> cover;
    };
    inline const Layout maps[]{
        {L"DuelOrbit","ORBITE","Three lanes around a central pillar. Peek from the sides.",
            {1,.56f,.16f},1950,1425,{{0,0,390,390,450},{860,475,330,490,260},{520,-730,380,270,205},{0,1190,435,470,315}}},
        {L"DuelFrost","BANQUISE","Long sightlines. Crouch behind low cover to move unseen.",
            {.28f,.81f,1},2650,1425,{{0,0,340,1040,270},{1430,790,480,250,300},{1125,-535,260,480,124},{300,-1225,470,400,480}}},
        {L"DuelCanopy","CANOPÉE","Close quarters. Flank through the pillars around the garden.",
            {.45f,1,.45f},1710,1590,{{0,0,690,430,200},{800,480,210,210,590},{800,-480,210,210,590},{0,965,200,360,360},{1005,1350,370,480,240}}},
        {L"DuelFoundry","FONDERIE","Staggered cover with long diagonal sightlines.",
            {1,.245f,.15f},2230,1360,{{350,215,340,760,270},{1260,-350,280,610,330},{1250,970,330,250,125},{0,1140,610,440,360}}},
        {L"DuelSpectrum","PRISME","Two bastions, one middle lane and four side windows.",
            {.76f,.48f,1},2110,1740,{{1030,0,300,620,245},{0,850,590,340,490},{1090,1260,300,360,245},{1150,-1010,410,230,260},{0,0,260,260,117}}}
    };
    inline int index(std::wstring_view name) {
        for(int i=0;i<5;i++) if(name==maps[i].file) return i;
        return -1;
    }
    template<class Fn> void each(const Layout& layout, Fn draw) {
        for(const auto& c:layout.cover) {
            draw(c);
            if(c.x!=0 || c.y!=0) draw(Cover{-c.x,-c.y,c.w,c.d,c.h});
        }
    }
}
