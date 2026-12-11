#pragma once

#include <vector>

namespace IntegratedBow::Hud {

    // An SVG rasterized to RGBA8, row pitch width * 4.
    struct DecodedSvg {
        int width{0};
        int height{0};
        std::vector<unsigned char> rgba;
    };

    // Reads and rasterizes an SVG file (port of Integrated Magics' DecodeSvgFile, spec 005 research R4). With
    // targetSize > 0 the image is targetSize x targetSize, the SVG scaled to fit and centered; with 0, the SVG's own
    // size. No game, D3D or ImGui types: the icon decode worker calls it from its own thread.
    // Defined in src/UI/HudIcons.cpp, next to the nanosvg implementation.
    [[nodiscard]] bool DecodeSvgFile(const char* path, int targetSize, DecodedSvg& out);
}
