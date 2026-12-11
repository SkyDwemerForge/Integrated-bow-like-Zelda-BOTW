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
        // Spec 007: the (set, element) under the cursor. hoveredSet -1 = none; hoveredElement = Layout::PopupElement.
        std::int8_t hoveredSet = -1;
        std::uint8_t hoveredElement = 0;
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

    // Spec 007 (data-model "SetView"): one bow and arrow set as the popup and the wheel draw it.
    struct SetView {
        bool empty = true;       // no bow and no arrow
        bool hasBow = false;
        bool available = false;  // the bow is in the inventory (the right copy)
        std::uint32_t bowFormID = 0;
        WeaponKind bowKind = WeaponKind::Bow;
        IconKey bowIcon;
        std::uint32_t ammoFormID = 0;  // 0: empty arrow element
        AmmoKind ammoKind = AmmoKind::Arrow;
        IconKey ammoIcon;
        std::int32_t ammoCount = 0;
        std::string bowName;
        std::string ammoName;
        // HUD tab preview of an empty set: built-in icons and a sample count.
        bool sample = false;
    };

    // Spec 007: the N sets. Published only while the popup or the wheel is open or in preview (research R9).
    struct SetsSnapshot {
        std::uint8_t count = 0;  // N; only the first `count` sets are valid
        std::uint8_t active = 0;
        std::array<SetView, 8> sets;
    };

    // Spec 007 (data-model "WheelSnapshot"): the in-game wheel in one frame.
    struct WheelSnapshot {
        bool open = false;
        bool preview = false;
        float pointerX = 0.f;  // vector from the ring center, screen pixels
        float pointerY = 0.f;
        std::int8_t hovered = -1;
        HintDevice hintDevice = HintDevice::Keyboard;
        std::array<int, 3> hotkeyKeys{-1, -1, -1};  // the combo that opened the wheel, for the "release" hint
        std::string hintUse;
        std::string hintCancel;
        std::string title;     // bow of the pointed set
        std::string subtitle;  // arrow of the pointed set, or why it cannot be used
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
            inline SetsSnapshot g_setsValue;    // NOSONAR
            inline WheelSnapshot g_wheelValue;  // NOSONAR
        }

        inline void PublishSets(const SetsSnapshot& s) {
            std::scoped_lock lock(detail::g_mutex);
            detail::g_setsValue = s;
        }

        [[nodiscard]] inline SetsSnapshot ReadSets() {
            std::scoped_lock lock(detail::g_mutex);
            return detail::g_setsValue;
        }

        inline void PublishWheel(const WheelSnapshot& s) {
            std::scoped_lock lock(detail::g_mutex);
            detail::g_wheelValue = s;
        }

        [[nodiscard]] inline WheelSnapshot ReadWheel() {
            std::scoped_lock lock(detail::g_mutex);
            return detail::g_wheelValue;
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
