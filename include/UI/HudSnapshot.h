#pragma once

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
    enum class IconSource : std::uint8_t { Builtin, Unique, Wheeler };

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
    };

    namespace Snapshot {
        namespace detail {
            inline std::mutex g_mutex;   // NOSONAR
            inline HudSnapshot g_value;  // NOSONAR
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
