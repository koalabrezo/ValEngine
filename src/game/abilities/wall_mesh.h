// A wall that stands on the floor along a line, made while playing for the materials of the game that expect one (the WallMesh of
// Neon's Fast Lane). The mesh itself is built by the game's code, which is not in its files: what its materials read from each vertex
// comes from their programs, and the rest is written down below as our choice.
#pragma once
#include "engine/physics/collision.h"
#include <cstdint>
#include <vector>

// WallHeight, MaskedTopOffset, MaskedSideOffset and ClientNumSubdivisions of the component.
struct WallShape {
    float high = 0, topBand = 0, endBand = 0;
    int pieces = 1;
};

struct WallVertex {
    Vec3 pos, tangent, normal;  // tangent: along the line; normal: level, across it
    float uv[4][2]{};
};

struct WallMesh {
    std::vector<WallVertex> v;
    std::vector<uint32_t> inner, rim;  // triangles of the part drawn opaque, and of the border drawn masked
    float length = 0;
};

// feet: along the floor, in order. What the programs of Sprinter_C_wallNew read from each vertex:
//   uv1 = (distance along the line, height over the floor): the vertex program lowers each vertex by uv1.y until the opening reaches
//         uv1.x, at OpenDistancePerSecond, and raises it in PointDuration;
//   uv2.x = distance to the nearer end: the pixel program fades the wall within MaskedSideOffset of the ends;
//   uv0.y = 0 at the top and 1 on the floor: the vertex program keeps its waves off the floor (above 0.75) and the pixel program draws
//         its top edge where it is small.
// Our choices: uv0.x counts the points of the line (1.5 halfway between the second and the third): the pixel program dissolves the
// wall where DissolveEnd * 1.2 - 0.2 + 0.02 * uv0.x falls, so a count in tens makes the dissolve run along the wall through the 2 s of
// DeactivateTimeline, while one in heights (up to 7) took it all away in its first 0.15 s; uv2.y, which neither program reads, is the
// distance from the top; the distance along is measured on the level, as the points of the line were laid; the border
// is the last MaskedSideOffset at each end and the last MaskedTopOffset at the top, the rest is the opaque part; each piece between
// two points is split in ClientNumSubdivisions, with the floor between them in a straight line.
WallMesh buildWall(const std::vector<Vec3>& feet, const WallShape& shape);
