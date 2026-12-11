#pragma once
#include <string>

#include "PCH.h"

// Spec 006 (research R1, data-model "ConsideredItem"): the item the popup and the Quick Choose act on. Read on demand,
// on the main thread, while the inventory is open.
namespace BowState {
    enum class ConsideredKind : std::uint8_t { None, Weapon, Ammo, Other };
    enum class ConsideredSource : std::uint8_t { NativeList, GfxPath, LastEquipped };

    // Which last-equipped item the fallback may use: a bow or crossbow, an arrow or bolt, or the most recent of the
    // two (contract popup-input.md §4).
    enum class ConsiderTarget : std::uint8_t { Any, Weapon, Ammo };

    struct ConsideredItem {
        ConsideredKind kind{ConsideredKind::None};
        RE::TESBoundObject* base{nullptr};
        RE::ExtraDataList* extra{nullptr};
        ConsideredSource source{ConsideredSource::NativeList};
        std::string name;
    };

    // The hovered row of the inventory (native list, then the GFx paths of the vanilla and SkyUI menus). When neither
    // can be read, the last item the player equipped (FR-002). A hover that was read never falls back, even when it
    // is not a bow or an arrow (FR-003).
    [[nodiscard]] ConsideredItem ReadConsidered(ConsiderTarget target);

    // The last-equipped fallback alone, for a given target (US2).
    [[nodiscard]] ConsideredItem ReadLastEquipped(ConsiderTarget target);

    // The item (this copy when `extra` is given) is in the player's inventory now (FR-004).
    [[nodiscard]] bool IsInPlayerInventory(const RE::TESBoundObject* base, const RE::ExtraDataList* extra);

    [[nodiscard]] const char* ConsideredKindName(ConsideredKind k) noexcept;
    [[nodiscard]] const char* ConsideredSourceName(ConsideredSource s) noexcept;
}
