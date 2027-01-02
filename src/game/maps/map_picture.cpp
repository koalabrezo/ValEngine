#include "game/maps/map_picture.h"
#include "engine/core/file_reader.h"
#include <cmath>

MapPicture readMapPicture(Bytes file) {
    FileReader l{std::move(file)};
    char mark[4];
    l.copy(mark, 4);
    if (std::memcmp(mark, MapPicture::kVersion, 4)) throw std::runtime_error("bad file");
    MapPicture p;
    for (float* n : {&p.xMultiplier, &p.yMultiplier, &p.xScalar, &p.yScalar}) {
        *n = l.one<float>();
        if (!std::isfinite(*n)) throw std::runtime_error("bad place");
    }
    if (p.xMultiplier == 0 || p.yMultiplier == 0) throw std::runtime_error("bad place");
    std::vector<TextureCpu> ts;
    std::vector<MaterialCpu> none;
    readMaterials(l, ts, none);
    if (ts.size() != 1 || ts[0].mips.empty() || ts[0].w > 8192 || ts[0].h > 8192) throw std::runtime_error("bad drawing");
    p.texture = std::move(ts[0]);
    if (const int f = p.texture.format; f != 1 && f != 3 && f != 7 && f != 87) throw std::runtime_error("a drawing without colors");
    p.texture.srgb = 0;  // ImGui mixes the colors as they are shown
    return p;
}
