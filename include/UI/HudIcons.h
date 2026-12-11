#pragma once

#include <d3d11.h>

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

#include "UI/HudSnapshot.h"
#include "UI/HudStyle.h"

// HUD icon textures (spec 005, research R4-R6, contract hud-icons.md).
//
// Threads: InitBuiltins, Builtin, Get, PumpUploads and ApplyColorGrading run on the render thread (the Present and D3D
// init hooks). IndexWheelerIcons and FindWheelerIcon run on the game's main thread (kDataLoaded and the HUD state).
namespace IntegratedBow::Hud::Icons {

    struct Image {
        ID3D11ShaderResourceView* srv{nullptr};
        int width{0};
        int height{0};
        // The decoded pixels, kept to recolor the texture when the icon color settings change.
        std::vector<unsigned char> source;
        [[nodiscard]] bool valid() const noexcept { return srv != nullptr; }
    };

    // Icons are rasterized at this size and scaled down by the GPU (research R4).
    inline constexpr int kIconPx = 256;

    // Data/SKSE/Plugins/IntegratedBow/resources/icons
    [[nodiscard]] std::filesystem::path IconDir();

    // Reads bow.svg, crossbow.svg, arrow.svg and bolt.svg synchronously. A missing or broken file is logged and its
    // icon stays empty. Called once from the D3D init hook.
    void InitBuiltins(ID3D11Device* device, ID3D11DeviceContext* context);
    // How many of the 4 built-in icons loaded.
    [[nodiscard]] int BuiltinCount();

    // The type's built-in icon, or nullptr when its file did not load.
    [[nodiscard]] const Image* Builtin(WeaponKind kind);
    [[nodiscard]] const Image* Builtin(AmmoKind kind);

    // The per-item icon for `key`, or `fallback` while it is being read, when it has no candidate, or when every
    // candidate failed. The first call for a key queues its first candidate on the decode worker.
    [[nodiscard]] const Image* Get(const IconKey& key, const Image* fallback);

    // Creates the textures of finished decodes, at most 2 per call; a failed candidate queues the next one (FR-009).
    // Once per frame, before ImGui::NewFrame.
    void PumpUploads();

    // Recolors every icon (tint, saturation, brightness) when these settings changed since the last call.
    void ApplyColorGrading(const IconColorStyle& color);

    // Lists Data/SKSE/Plugins/wheeler/resources/icons_custom once and maps each file to the runtime FormID of its bow,
    // crossbow or ammo. No image is read. Main thread, at kDataLoaded.
    void IndexWheelerIcons();
    // The Wheeler icon file of a form, or nullptr. Main thread.
    [[nodiscard]] const std::string* FindWheelerIcon(std::uint32_t formID);
}
