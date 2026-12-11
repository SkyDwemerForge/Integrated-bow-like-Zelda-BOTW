#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "UI/SvgDecode.h"

// Background SVG decoding for the per-item HUD icons (spec 005, research R6; port of Integrated Magics'
// IconDecodeWorker). One detached thread reads and rasterizes files; the render thread submits requests and takes the
// results, then creates the textures itself. The worker touches no game, D3D or ImGui state.
namespace IntegratedBow::Hud::IconDecodeWorker {

    struct Request {
        std::uint32_t formID{0};
        std::string path;
        int targetPx{0};
    };

    struct Result {
        std::uint32_t formID{0};
        std::string path;
        bool ok{false};
        DecodedSvg image;
        float ms{0.f};
    };

    // Queues a decode. Starts the worker thread on the first call.
    void Submit(Request request);

    // Moves out at most `max` finished results, oldest first.
    [[nodiscard]] std::vector<Result> Take(std::size_t max);
}
