#pragma once

#include <cstdint>
#include <filesystem>
#include <functional>
#include <string>
#include <vector>

// The bow HUD style (spec 005, data-model.md "HudStyle"). No ImGui and no SKSE Menu Framework here: both the HUD
// drawer (real ImGui) and the menu tab (ImGuiMCP) include this header (research R3).
//
// Colors use the Integrated Magics format, which is ImGui's ImU32 written in hex: 0xAABBGGRR (contract
// hud-style-ini.md).
namespace IntegratedBow::Hud {

    enum class Anchor : std::uint8_t {
        TopLeft = 0,
        TopCenter,
        TopRight,
        MiddleLeft,
        Center,
        MiddleRight,
        BottomLeft,
        BottomCenter,
        BottomRight,
    };
    inline constexpr int kAnchorCount = 9;

    enum class Shape : std::uint8_t { Circle = 0, Rounded, Polygon };
    inline constexpr int kShapeCount = 3;

    enum class VisibilityFlag : std::uint8_t {
        Always = 1u << 0,
        BowModeActive = 1u << 1,
        InCombat = 1u << 2,
        WeaponDrawn = 1u << 3,
    };

    struct ShapeVertex {
        float x = 0.f;
        float y = 0.f;
        bool operator==(const ShapeVertex&) const = default;
    };

    inline constexpr int kPolygonMinVertices = 3;
    inline constexpr int kPolygonMaxVertices = 64;

    // Value ranges (data-model.md). Used by the ini reader to reject a value and by the menu sliders.
    namespace Range {
        inline constexpr float kFadeTimeMax = 2.f;
        inline constexpr float kOffsetMax = 4000.f;
        inline constexpr float kScaleMin = 0.25f;
        inline constexpr float kScaleMax = 4.f;
        inline constexpr float kArrowOffsetMax = 3.f;
        inline constexpr float kRadiusMin = 8.f;
        inline constexpr float kRadiusMax = 200.f;
        inline constexpr float kRingWidthMax = 20.f;
        inline constexpr float kIconSizeMin = 0.1f;
        inline constexpr float kIconSizeMax = 2.f;
        inline constexpr float kIconOffsetMax = 1.f;
        inline constexpr float kNumberSizeMin = 6.f;
        inline constexpr float kNumberSizeMax = 64.f;
        inline constexpr float kNumberOffsetMax = 1.f;
        inline constexpr float kNumberGapMax = 20.f;
        inline constexpr float kShadowOffsetMax = 10.f;
        inline constexpr float kPopupScaleMin = 0.5f;
        inline constexpr float kPopupScaleMax = 4.f;
        inline constexpr float kPopupOffsetMax = 2000.f;
        inline constexpr float kActivationHintScaleMin = 0.25f;
        inline constexpr float kActivationHintScaleMax = 4.f;
        inline constexpr float kActivationHintOffsetMax = 500.f;
    }

    struct ElementStyle {
        Shape shape = Shape::Circle;
        float radius = 40.f;
        float cornerSize = 8.f;
        std::vector<ShapeVertex> polygon;
        std::uint32_t bgColor = 0xC80C0C0Cu;
        std::uint32_t ringColor = 0x96464646u;
        float ringWidth = 2.5f;
        float iconSize = 1.0f;
        float iconOffsetX = 0.f;
        float iconOffsetY = 0.f;
        bool operator==(const ElementStyle&) const = default;
    };

    struct NumberStyle {
        float size = 14.f;
        std::uint32_t color = 0xFFDDDDDDu;
        std::uint32_t zeroColor = 0xFF4040E0u;  // red in 0xAABBGGRR
        float offsetY = -0.38f;
        float gap = 1.f;
        bool shadow = true;
        std::uint32_t shadowColor = 0xCC000000u;
        float shadowOffsetX = 1.f;
        float shadowOffsetY = 1.f;
        bool operator==(const NumberStyle&) const = default;
    };

    struct IconColorStyle {
        std::uint32_t tintColor = 0x00000000u;
        float tintStrength = 1.f;
        std::uint8_t saturation = 255;
        std::uint8_t brightness = 128;
        std::uint8_t alpha = 230;
        bool operator==(const IconColorStyle&) const = default;
    };

    struct FontStyle {
        std::string path = R"(.\Data\SKSE\Plugins\IntegratedBow\resources\fonts\FuturaStd-Book.otf)";
        bool operator==(const FontStyle&) const = default;
    };

    // Spec 006 (contract popup-style-ini.md): the choose popup's own settings. Shapes, colors and icons of the elements
    // come from the HUD style.
    // Spec 006: the button icons of the popup's hints and of the activation hint, always these, whatever device is in
    // use. Keyboard shows the keyboard and mouse combos; Xbox and PlayStation show the controller combos.
    enum class ButtonIcons : std::uint8_t { Keyboard = 0, Xbox, PlayStation };
    inline constexpr int kButtonIconsCount = 3;

    struct PopupStyle {
        float scale = 1.6f;
        float offsetX = 0.f;
        float offsetY = 0.f;
        std::uint32_t highlightColor = 0xFF7AD2FFu;  // gold in 0xAABBGGRR
        std::uint32_t hoverFillColor = 0x40FFFFFFu;
        std::uint32_t backdropColor = 0x80000000u;
        // Spec 007: the ring around the active set.
        std::uint32_t activeColor = 0xFFFFFFFFu;
        bool operator==(const PopupStyle&) const = default;
    };

    // Spec 007 (contract wheel-style-ini.md): the in-game wheel of bow and arrow sets.
    struct WheelStyle {
        float scale = 1.2f;
        float offsetX = 0.f;
        float offsetY = 0.f;
        std::uint32_t activeColor = 0xFFFFFFFFu;
        std::uint32_t highlightColor = 0xFF7AD2FFu;
        std::uint32_t hoverFillColor = 0x40FFFFFFu;
        std::uint32_t backdropColor = 0x40000000u;
        bool operator==(const WheelStyle&) const = default;
    };

    // Spec 006: the icon of the bow mode hotkey (or combo), under the bow element. Offsets in style pixels, from the
    // default place (centered, a little below the bow element); size relative to the HUD scale.
    struct ActivationHintStyle {
        bool enabled = true;
        float scale = 1.f;
        float offsetX = 0.f;
        float offsetY = 0.f;
        bool operator==(const ActivationHintStyle&) const = default;
    };

    struct HudStyle {
        bool enabled = true;
        std::uint8_t visibility = static_cast<std::uint8_t>(VisibilityFlag::BowModeActive) |
                                  static_cast<std::uint8_t>(VisibilityFlag::InCombat) |
                                  static_cast<std::uint8_t>(VisibilityFlag::WeaponDrawn);
        float fadeTime = 0.15f;
        // Show the HUD even with no bow chosen (empty bow element) and no arrow (empty arrow element, count 0).
        bool showWithoutItems = false;

        Anchor anchor = Anchor::BottomRight;
        float offsetX = -260.f;
        float offsetY = -20.f;
        float scale = 1.f;
        float arrowOffsetX = 0.f;
        float arrowOffsetY = -1.10f;
        bool drawArrowOnTop = true;

        ElementStyle bow;
        ElementStyle arrow;
        NumberStyle number;
        IconColorStyle iconColor;
        FontStyle font;
        ButtonIcons buttonIcons = ButtonIcons::Keyboard;
        PopupStyle popup;
        WheelStyle wheel;
        ActivationHintStyle activationHint;

        // Incremented by every Style::Edit. Not saved.
        std::uint32_t revision = 0;

        [[nodiscard]] bool Has(VisibilityFlag f) const noexcept {
            return (visibility & static_cast<std::uint8_t>(f)) != 0;
        }
        void Set(VisibilityFlag f, bool on) noexcept {
            if (on)
                visibility = static_cast<std::uint8_t>(visibility | static_cast<std::uint8_t>(f));
            else
                visibility = static_cast<std::uint8_t>(visibility & ~static_cast<std::uint8_t>(f));
        }
    };

    namespace Style {
        // The regular polygon with n vertices, the first one at the top, clockwise on screen (y down), in [-1, 1].
        [[nodiscard]] std::vector<ShapeVertex> RegularPolygon(int n);
        // A star with `points` tips, inner radius `inner` (Integrated Magics' SlotShapeConfig::SetStar).
        [[nodiscard]] std::vector<ShapeVertex> Star(int points, float inner);

        // Every field at its default (data-model.md).
        [[nodiscard]] HudStyle Defaults();

        // A copy of the live style. Thread-safe: the menu tab and the HUD drawer run on different threads.
        [[nodiscard]] HudStyle Snapshot();
        // Changes the live style under the lock and bumps `revision`.
        void Edit(const std::function<void(HudStyle&)>& fn);

        // Data/SKSE/Plugins/IntegratedBow_Styles.ini, next to the DLL
        [[nodiscard]] std::filesystem::path FilePath();
        // A path read from the ini (the font): absolute as is; relative to the game folder when it exists there,
        // otherwise relative to Data/SKSE/Plugins.
        [[nodiscard]] std::filesystem::path ResolveDataPath(const std::string& path);

        // Reads styles.ini (contract hud-style-ini.md). A missing file keeps the defaults; a bad key falls back to its
        // own default with one warning. Called at plugin load, before the game creates its D3D device.
        void Load();
        // Writes every key. Called by the menu's "Apply changes".
        void Save();
    }
}
