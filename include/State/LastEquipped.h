#pragma once
#include <cstdint>

#include "PCH.h"

// Spec 006 (research R2, data-model "LastEquipped"): the last bow or crossbow and the last arrow or bolt the player
// equipped, for the popup's fallback when the hovered item cannot be read (FR-002).
namespace BowState {
    struct LastWeapon {
        RE::FormID formID{0};
        std::uint16_t uniqueID{0};
        std::uint64_t order{0};
    };

    struct LastAmmo {
        RE::FormID formID{0};
        std::uint64_t order{0};
    };

    // Registers the TESEquipEvent sink. Called at kDataLoaded.
    void RegisterLastEquippedSink();

    [[nodiscard]] LastWeapon GetLastWeapon() noexcept;
    [[nodiscard]] LastAmmo GetLastAmmo() noexcept;
}
