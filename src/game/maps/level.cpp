#include "game/maps/level.h"
#include "game/maps/arenas.h"
#include <cmath>
#include <filesystem>
#include <iterator>

namespace {
    constexpr int kMetal = 5, kWood = 6, kGlass = 8, kGlassFloor = 37;  // EAresSurfaceType

    std::vector<Block> createRoom() {
        const Vec3 surface{.42f, .44f, .46f}, pair{.62f, .56f, .46f}, cx{.25f, .48f, .52f}, orange{.75f, .38f, .16f};
        return {{{{-2000, -1500, -50}, {3000, 1500, 0}}, surface}, {{{-2050, -1500, 0}, {-2000, 1500, 500}}, pair},
            {{{3000, -1500, 0}, {3050, 1500, 500}}, pair}, {{{-2050, -1550, 0}, {3050, -1500, 500}}, pair},
            {{{-2050, 1500, 0}, {3050, 1550, 500}}, pair}, {{{600, -1000, 0}, {760, -300, 300}}, pair},
            {{{600, 300, 0}, {760, 1000, 300}}, pair}, {{{1300, -150, 0}, {1500, 50, 110}}, cx, -.35f, kMetal},
            {{{1500, 250, 0}, {1700, 450, 200}}, cx, -.35f, kMetal}, {{{0, 700, 0}, {200, 1000, 40}}, orange, -.35f, kWood},
            {{{200, 700, 0}, {400, 1000, 80}}, orange, -.35f, kWood}, {{{400, 700, 0}, {600, 1000, 120}}, orange, -.35f, kWood}};
    }
    void trainingRoom(Level& level) {
        level.blocks = createRoom();
        level.start.pos = {-1200, 0, 1};
    }

    // Skins map: a floor of glass high in the sky of Ascent. The five bots stand side by side on a low stage, in front of the glass wall
    // where the name floats. The colors of the blocks are only seen while the sky was not read from the game.
    void skinsRange(Level& level) {
        constexpr float side = 1600, back = 2400, behind = -1000, high = 900, rail = 100, thin = 8, over = 4000;
        constexpr float row = 1500, gap = 240, step = 12, deep = 130, half = gap * 2 + 150;
        level.isSkinsRange = true;
        level.isBackdrop = true;
        level.file = std::filesystem::path(level.file).replace_filename(L"Sky.map").wstring();
        const auto glass = [&](const Box& box, float joints, float milk, int surface) {
            level.glass.push_back({box, joints, milk});
            level.blocks.push_back({box, {.55f, .68f, .76f}, 0, surface});
        };
        // the farthest first. The game has a kind of glass made to be walked on, with steps of its own
        glass({{back, -side, 0}, {back + thin, side, high}}, 800, 0, kGlass);
        glass({{behind, -side, -20}, {back, side, 0}}, 400, .02f, kGlassFloor);
        glass({{behind, -side, 0}, {back, -side + thin, rail}}, 800, .02f, kGlass);
        glass({{behind, side - thin, 0}, {back, side, rail}}, 800, .02f, kGlass);
        glass({{behind, -side, 0}, {behind + thin, side, rail}}, 800, .02f, kGlass);
        glass({{row - deep, -half, 0}, {row + deep, half, step}}, 0, .28f, kMetal);
        level.playerWalls = {{{behind - 40, -side - 40, 0}, {behind, side + 40, over}}, {{back, -side - 40, 0}, {back + 40, side + 40, over}},
            {{behind, -side - 40, 0}, {back, -side, over}}, {{behind, side, 0}, {back, side + 40, over}}};
        level.start.pos = {0, 0, 1};
        for (int k = -2; k <= 2; k++) level.botSpots.push_back({row, float(k) * gap, step});
        level.map.sun = {-.6869f, .3760f, .6219f};
        level.skyColor = Vec3{.33f, .42f, .62f};
        level.sign = SignSpot{L"@koalabrezo", {back - 60, 0, 520}, 1500, 14};
    }

    // The place behind the main menu: the sky of the skins map, with nothing in front.
    void menuSky(Level& level) {
        level.isMenu = level.isBackdrop = true;
        level.file = std::filesystem::path(level.file).replace_filename(L"Sky.map").wstring();
        level.blocks = {{{{-100, -100, -50}, {100, 100, 0}}, {.55f, .68f, .76f}}};
        level.start.pos = {0, 0, 1};
        level.skyColor = Vec3{.33f, .42f, .62f};
    }

    // Rhythm room: a platform open to the sky. The orbs appear ahead, centered at the height of the eyes. What is seen is drawn by
    // SpaceScene (app/rhythm); the block here only stops the player and the bullets.
    void rhythmRoom(Level& level) {
        constexpr float half = 640, front = 800, eye = 175, over = 900, thick = 40;
        // as wide as the area of the orbs and with its proportion; ahead, the same floor goes on, broken, until that area
        const Box ground{{260 - half * 2 * 9 / 16, -half, -50}, {260, half, 0}};
        const Vec3 &a = ground.min, &b = ground.max;
        level.blocks = {{{a, {front, b.y, 0}}, {}, 0, kMetal}};
        level.playerWalls = {{{a.x - thick, a.y, 0}, {a.x, b.y, over}}, {{b.x, a.y, 0}, {b.x + thick, b.y, over}},
            {{a.x - thick, a.y - thick, 0}, {b.x + thick, a.y, over}}, {{a.x - thick, b.y, 0}, {b.x + thick, b.y + thick, over}}};
        level.start.pos = {0, 0, 1};
        level.skyColor = Vec3{};
        level.screen = WallScreen{{front, 0, eye}, half * 2, {2000, 0, 440}, 2720, ground};
    }

    // Turns the sky so that the big islands and the golden clouds stay behind the bots, with the sun at their side.
    void placeSky(MapCpu& sky) {
        const float a = -45 * .0174532925f, c = std::cos(a), s = std::sin(a);
        const auto turn = [&](float& x, float& y) {
            const float before = x;
            x = x * c - y * s;
            y = before * s + y * c;
        };
        for (PieceCpu& p : sky.pieces)
            for (int row = 0; row < 4; row++) turn(p.m[row * 4], p.m[row * 4 + 1]);
        turn(sky.sun.x, sky.sun.y);
        sky.fog[0] = 0;  // up here the air is clear: it shows what is below the floor
    }

    // Floating sparring decks. Only load-bearing solids enter the physics world.
    void arena(Level& l) {
        const auto& m=Arenas::maps[Arenas::index(l.name)];
        l.isBackdrop=true;
        l.file=std::filesystem::path(l.file).replace_filename(L"Sky.map").wstring();
        const float x=m.half,y=m.side;
        const Vec3 iron{.058f,.088f,.131f}, floor{.233f,.278f,.34f};
        const auto part=[&](float a,float b,float z,float w,float d,float h,Vec3 color,float line=0.f) {
            l.blocks.push_back({{{a-w/2,b-d/2,z},{a+w/2,b+d/2,z+h}},color,line,kMetal});
        };
        l.start.pos={-x+270,0,1};
        part(0,0,-66,2*x,2*y,66,floor,-.095f);
        for(float sign:{-1.f,1.f}) {
            part(sign*(x+30),0,-20,60,2*y+120,610,iron);
            part(0,sign*(y+30),-20,2*x,60,256,iron);
            l.playerWalls.push_back({{-x,sign*y-1,230},{x,sign*y+1,1600}});
        }
        Arenas::each(m,[&](Arenas::Cover c){part(c.x,c.y,0,c.w,c.d,c.h,iron);});
        l.sign=SignSpot{std::wstring(l.name.begin()+4,l.name.end()),{x-14,0,414},770,7};
        l.skyColor=Vec3{.4f,.55f,.81f};
        l.map.sun={-.5f,.35f,.8f};
    }
    void dressArena(Level& l,int id) {
        const auto& m=Arenas::maps[id];
        const float x=m.half,y=m.side;
        const Vec3 accent=m.accent, neon=accent*2.7f, iron{.053f,.07f,.105f}, matte{.105f,.134f,.17f};
        const Vec3 white{.76f,.81f,.86f}, shell=white*.61f+accent*.26f, dark=accent*.17f+iron*.55f;
        const auto trim=[&](float a,float b,float z,float w,float d,float h,Vec3 color,float angle=0.f,bool lit=false) {
            l.blocks.push_back({{{a-w/2,b-d/2,z},{a+w/2,b+d/2,z+h}},color,lit?kGlows:0,kMetal,0,angle});
        };
        // Bevels, inlaid distance markings and contact shadows.
        for(float s:{-1.f,1.f}) {
            trim(0,s*(y-34),.2f,x*2,66,1,iron);
            trim(0,s*(y-80),.2f,x*2,4,1,accent);
            trim(0,s*325,.12f,x*2,4,1,white);
            trim(s*(x-515),0,.22f,6,y*2,1,accent);
            for(int j=-7;j<=7;++j)
                trim(s*(x-535),100.f*j,.23f,j%3?16.f:27.f,4,1,white);
            for(int j=-3;j<=3;++j) {
                const float px=x*(j/3.5f);
                trim(px,s*(y-2),29,x/3.5f-11,6,171,(j%2)?shell:matte);
                trim(px,s*(y-6),214,x/3.5f-15,5,6,neon,0,true);
                const float tall=(j%2==0?550.f:384.f)+id*24;
                trim(px,s*(y+107),0,100,150,tall,iron);
                trim(px,s*(y+27),243,61,13,tall-250,dark);
                trim(px,s*(y+18),tall-160,8,7,125,neon,0,true);
                trim(px,s*(y+107),tall,130,178,14,shell);
                if(j%2==0) {
                    trim(px,s*(y-60),tall+14,120,490,40,matte);
                    trim(px,s*(y-197),tall+8,78,172,8,neon,0,true);
                }
            }
            for(int j=-4;j<=4;++j) {
                const float py=j*y/4.5f;
                trim(s*(x-3),py,26,6,y/4.5f-11,244,j%2?matte:shell);
                trim(s*(x-7),py,277,6,y/4.5f-20,6,neon,0,true);
                if(std::abs(j)>1) trim(s*(x-4),py,304,6,y/4.5f-27,270,dark);
            }
            trim(s*x,0,588,95,2*y+118,25,shell);
            for(int j=0;j<20;j++) {
                const float ax=(j-9.5f)*x/10, h=135.f+float((j*727+id*209)%775);
                trim(ax*2.7f,s*(y+2300+400*(j%3)),0,235+float(j%4)*80,480,h,dark);
                trim(ax*2.7f,s*(y+2300+400*(j%3)),h,172,240,64,matte);
            }
        }
        for(int i=0;i<36;i++) {
            const float a=i*.17453293f;
            trim(570*std::cos(a),570*std::sin(a),.3f,i%3?5.f:16.f,87,1,accent,a);
        }
        Arenas::each(m,[&](Arenas::Cover c) {
            const float h=c.h, ax=c.x, by=c.y;
            trim(ax,by,1.3f,c.w+23,c.d+23,1,matte);
            trim(ax,by,h,c.w-8,c.d-8,1,shell);
            const Vec3 face=h>350?dark:h<160?accent:shell;
            for(float s:{-1.f,1.f}) {
                const auto panel=[&](bool side,float along,float offset,float z,float length,float height,Vec3 tint,bool glow=false) {
                    const float outer=s*((side?c.d:c.w)*.5f+offset);
                    trim(ax+(side?along:outer),by+(side?outer:along),z,side?length:2,side?2:length,height,tint,0,glow);
                };
                for(bool side:{true,false}) {
                    const float width=side?c.w:c.d;
                    panel(side,0,.7f,18,width-22,h-48,face);
                    panel(side,0,1, h-18,width-18,5,neon,true);
                    panel(side,0,2.1f,26,width-38,10,matte);
                    panel(side,-width*.33f,2.1f,45,13,h-92,h>350?shell:dark);
                    panel(side,width*.29f,2.1f,h-67,width*.22f,16,dark);
                    for(int i=0;i<4;i++) panel(side,width*.29f+7*i-11,3.3f,h-64,3,9,accent,true);
                    if(h>350) for(int j=0;j<4;j++) panel(side,0,2.4f,h-95-26.f*j,width*.35f,8,matte);
                }
            }
        });
    }

    // Rooms made in code. The name is the file name requested, without extension.
    struct BuiltIn {
        const wchar_t* name;
        void (*build)(Level&);
    };

    constexpr BuiltIn kBuiltIns[] = {{L"Menu", menuSky}, {L"Skins", skinsRange}, {L"Rhythm", rhythmRoom}};
}

void buildLevel(Level& level, const std::wstring& request) {
    level.file = request;
    level.name = std::filesystem::path(request).stem().wstring();
    void (*build)(Level&) = trainingRoom;
    bool isRoom = false;
    for (const BuiltIn& b : kBuiltIns)
        if (level.name == b.name) {
            build = b.build;
            isRoom = true;
        }
    const int duel=Arenas::index(level.name);
    if(duel>=0) build=arena;
    build(level);
    if (isRoom && !level.isBackdrop) level.file.clear();
    for (const Block& b : level.blocks) level.blocksWorld.add(b.box, 0, b.surface);
    for (const Box& b : level.playerWalls) level.blocksWorld.add(b, 1);
    level.blocksWorld.prepare();
    if(duel>=0) dressArena(level,duel);
}

bool loadLevelFile(Level& level, std::string& error) {
    level.hasMap = loadMap(level.file, level.map, error);
    if (level.hasMap && level.isBackdrop) placeSky(level.map);
    else if (level.hasMap && level.air.load(std::filesystem::path(level.file).replace_extension(L".air").wstring()))
        level.air.scale(level.map.indirectLight);
    return level.hasMap;
}

void startFromMap(Level& level) {
    if (level.map.spawnPoints.empty()) return;
    // they stand a little over the floor
    constexpr float kOver = 50, kUnder = 300;
    Vec3& at = level.start.pos = level.map.spawnPoints[0].pos;
    if (const RayHit floor = level.world().raycast(at + Vec3{0, 0, kOver}, at - Vec3{0, 0, kUnder}, true); floor.found)
        at.z += kOver - (kOver + kUnder) * floor.t;
    level.startYaw = level.map.spawnPoints[0].yaw;
}
