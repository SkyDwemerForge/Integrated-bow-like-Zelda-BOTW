#pragma once

#include <d3d11.h>

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

#include "UI/HudSnapshot.h"
#include "UI/HudStyle.h"

namespace RE {
    class TESForm;
}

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

    // Data/SKSE/Plugins/wheeler/resources/icons: Wheeler's default icons. bow.svg, crossbow.svg and arrow.svg come with
    // Wheeler (or an icon overhaul for it); bolt.svg, which Wheeler lacks, is the only icon this mod ships, in the same
    // folder.
    [[nodiscard]] std::filesystem::path IconDir();

    // Reads bow.svg, crossbow.svg, arrow.svg and bolt.svg from IconDir() synchronously. A missing or broken file is
    // logged and its icon stays empty. Called once from the D3D init hook.
    void InitBuiltins(ID3D11Device* device, ID3D11DeviceContext* context);
    // How many of the 4 built-in icons loaded.
    [[nodiscard]] int BuiltinCount();

    // Spec 006 (FR-013): the action hint icons of the choose popup, from Wheeler's wheeler/resources/key. Not
    // recolored.
    enum class ButtonIcon : std::uint8_t { Choose = 0, Clear, Close };

    // The icon set of the "Button icons" setting.
    [[nodiscard]] constexpr HintDevice HintDeviceOf(ButtonIcons icons) noexcept {
        switch (icons) {
            case ButtonIcons::Xbox:
                return HintDevice::Xbox;
            case ButtonIcons::PlayStation:
                return HintDevice::PlayStation;
            default:
                return HintDevice::Keyboard;
        }
    }
    // Reads the 9 button SVGs synchronously; a missing file is logged and its hint falls back to text. Called once from
    // the D3D init hook, after InitBuiltins.
    void InitButtons();
    // The icon of an action for a device, or nullptr.
    [[nodiscard]] const Image* GetButtonIcon(ButtonIcon action, HintDevice device);
    // The text drawn when the icon is missing ("LMB", "A", ...).
    [[nodiscard]] const char* ButtonFallbackText(ButtonIcon action, HintDevice device);

    // Spec 006: the Wheeler icon (wheeler/resources/key) of one hotkey key, a unified code (keyboard scan code 0..255,
    // mouse 256..265, gamepad 266 + index 0..15). Gamepad keys use the Xbox or PlayStation drawing of `device`. nullptr
    // when Wheeler has no icon for the key or its file did not load. The first request for a file reads it
    // synchronously (one file, a few ms); later ones hit the cache. Render thread.
    [[nodiscard]] const Image* GetKeyIcon(int code, HintDevice device);
    // The text drawn for a key with no icon ("'", "Num 7", "M4", "LB", ...).
    [[nodiscard]] std::string KeyText(int code, HintDevice device);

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

    // Lists Data/SKSE/Plugins/wheeler/resources/icons_custom once: maps each FID_ file to the runtime FormID of its
    // bow, crossbow or ammo, and each KWD_ file to its keyword editor ID. No image is read. Main thread, at
    // kDataLoaded.
    void IndexWheelerIcons();
    // The Wheeler FID_ icon file of a form, or nullptr. Main thread.
    [[nodiscard]] const std::string* FindWheelerIcon(std::uint32_t formID);
    // The Wheeler KWD_ icon files of a form's keywords, in the form's keyword order, without duplicates. Main thread.
    [[nodiscard]] std::vector<std::string> FindWheelerKeywordIcons(const RE::TESForm* form);
}
