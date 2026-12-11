#pragma once

#include <array>
#include <atomic>
#include <cstdint>
#include <mutex>
#include <string>
#include <vector>

// What the HUD shows in one frame (spec 005, data-model.md "HudSnapshot"). Written by the game's main thread (the
// PollInputDevices hook), read by the Present hook. The Present hook never touches game forms, the inventory or actors
// (research R7). No ImGui and no game types here.
namespace IntegratedBow::Hud {

    enum class WeaponKind : std::uint8_t { Bow, Crossbow };
    enum class AmmoKind : std::uint8_t { Arrow, Bolt };
    enum class IconSource : std::uint8_t { Builtin, Wheeler, WheelerKeyword };

    struct IconCandidate {
        IconSource source = IconSource::Builtin;
        std::string path;
        bool operator==(const IconCandidate&) const = default;
    };

    // The per-item icon files that exist on disk, best first (contract hud-icons.md). Empty: the type's built-in icon.
    struct IconKey {
        std::uint32_t formID = 0;
        std::vector<IconCandidate> candidates;
        bool operator==(const IconKey&) const = default;
    };

    // Spec 006: which button icons a hint uses. Keyboard when the last input came from the keyboard or the mouse;
    // otherwise the controller drawing chosen in the HUD tab (FR-013).
    enum class HintDevice : std::uint8_t { Keyboard, Xbox, PlayStation };

    struct HudSnapshot {
        bool shouldDraw = false;
        bool preview = false;

        std::uint32_t bowFormID = 0;
        WeaponKind bowKind = WeaponKind::Bow;
        IconKey bowIcon;

        std::uint32_t ammoFormID = 0;  // 0: no arrow to show
        AmmoKind ammoKind = AmmoKind::Arrow;
        IconKey ammoIcon;
        std::int32_t ammoCount = 0;

        // The activation hotkey drawn under the bow element: unified codes (empty fields -1) of the combo of the device
        // in use, and which icons draw it. All -1: nothing to draw (hint off, or no combo set).
        std::array<int, 3> activationKeys{-1, -1, -1};
        HintDevice activationDevice = HintDevice::Keyboard;
    };

    // Spec 006 (data-model "PopupSnapshot"): what the choose popup and the Quick Choose message show in one frame.
    // The bow and arrow icons, kinds and count come from the HudSnapshot (the current choice). Texts arrive resolved.
    struct PopupSnapshot {
        bool open = false;
        bool preview = false;
        float cursorX = 0.f;
        float cursorY = 0.f;
        std::uint8_t hovered = 0;  // Layout::PopupElement
        bool acceptsBow = false;
        bool acceptsArrow = false;
        bool locked = false;  // bow mode active: nothing can change (FR-004a)
        HintDevice hintDevice = HintDevice::Keyboard;
        std::string hintChoose;
        std::string hintClear;
        std::string hintClose;
        std::string status;  // the considered item's name, "no item" or the bow mode warning

        std::string toastText;
        std::int64_t toastStartMs = 0;  // steady clock, ms
    };

    // The screen size of the last Present, for the popup's cursor and hit test on the main thread.
    namespace Screen {
        inline std::atomic<float> g_w{1920.f};  // NOSONAR
        inline std::atomic<float> g_h{1080.f};  // NOSONAR
    }

    namespace Snapshot {
        namespace detail {
            inline std::mutex g_mutex;          // NOSONAR
            inline HudSnapshot g_value;         // NOSONAR
            inline PopupSnapshot g_popupValue;  // NOSONAR
        }

        inline void PublishPopup(const PopupSnapshot& s) {
            std::scoped_lock lock(detail::g_mutex);
            detail::g_popupValue = s;
        }

        [[nodiscard]] inline PopupSnapshot ReadPopup() {
            std::scoped_lock lock(detail::g_mutex);
            return detail::g_popupValue;
        }

        inline void Publish(const HudSnapshot& s) {
            std::scoped_lock lock(detail::g_mutex);
            detail::g_value = s;
        }

        [[nodiscard]] inline HudSnapshot Read() {
            std::scoped_lock lock(detail::g_mutex);
            return detail::g_value;
        }
    }
}
