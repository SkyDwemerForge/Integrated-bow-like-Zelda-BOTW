#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace IntegratedBow::Hud {

    // A per-form icon name in the format of Wheeler's custom icons (spec 005, contract hud-icons.md; port of
    // Integrated Magics): "FID_<plugin>_0X<local form ID in hex>.svg", for example "FID_Skyrim.esm_0X0139B5.svg".
    // The name splits at the last "_0x", so a plugin name may itself contain "_0x".
    struct WheelerIconName {
        std::string plugin;
        std::uint32_t localID{0};
    };

    // Parses a file name (not a path). "FID_", "_0x" and ".svg" match in any case; the ID is 1-8 hex digits, leading
    // zeros allowed. Returns std::nullopt for any other name. No game types: safe to unit-test.
    [[nodiscard]] std::optional<WheelerIconName> ParseWheelerIconName(std::string_view fileName);

    // A per-keyword icon name in the format of Wheeler's custom icons: "KWD_<keyword editor ID>.svg", for example
    // "KWD_AWIO_WEAP_Katana1H.svg". "KWD_" and ".svg" match in any case. Returns the editor ID as written, or
    // std::nullopt for any other name (an empty ID included). No game types: safe to unit-test.
    [[nodiscard]] std::optional<std::string> ParseWheelerKeywordIconName(std::string_view fileName);
}
