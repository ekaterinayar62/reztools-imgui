#pragma once

#include <array>
#include <cstdint>

struct ImFont;

namespace rez {

struct Fonts {
    ImFont* regular;
    ImFont* semibold;
    ImFont* display;
    ImFont* icons;
    std::array<std::array<ImFont*, 11>, 4> raster;
    std::uint64_t sprites;

    ImFont* RasterFont(ImFont* style, float pixels) const;
};

void Draw(const Fonts& fonts);

}
