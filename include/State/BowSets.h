#pragma once
#include <array>
#include <cstddef>
#include <cstdint>

#include "PCH.h"
#include "Persistence/SaveBowDB.h"

// Spec 007: the bow and arrow sets (research R1). The sets are the source of truth; the chosen bow and the preferred
// arrow of spec 006 (IntegratedBowState::chosenBow, BowConfig::chosenBowFormID/chosenBowUniqueID/preferredArrowFormID)
// are only the mirror of the active set, which the bow mode, the HUD, DIII and the restore keep reading.
// Everything here runs on the main thread (PollInputDevices hook).
namespace BowState {

    struct BowSet {
        std::uint32_t bowFormID{0};
        std::uint16_t bowUniqueID{0};  // the exact copy (ExtraUniqueID); 0 = any copy of the form (research R2)
        std::uint32_t arrowFormID{0};

        [[nodiscard]] bool HasBow() const { return bowFormID != 0; }
        [[nodiscard]] bool IsEmpty() const { return bowFormID == 0 && arrowFormID == 0; }
        bool operator==(const BowSet&) const = default;
    };

    inline constexpr std::size_t kMaxSets = 8;

    namespace BowSets {
        [[nodiscard]] const BowSet& At(std::size_t i);
        [[nodiscard]] std::uint8_t Active();
        // N: BowConfig::setCount, 1..8 (FR-002).
        [[nodiscard]] int VisibleCount();

        // Edit one set. On the active set the mirror changes too. Each returns whether the set changed.
        bool SetBow(std::size_t i, RE::TESObjectWEAP* weap, RE::ExtraDataList* extra);
        bool SetArrow(std::size_t i, RE::TESAmmo const* ammo);
        bool ClearBow(std::size_t i);
        bool ClearArrow(std::size_t i);

        // Makes set i the active one, only when i < N and its bow is available. Equips nothing (FR-018).
        bool Activate(std::size_t i);
        // Mirror = active set.
        void ApplyActiveToMirror();
        // Mirror empty and the active set's bow available again: rebuild the mirror (research R1).
        void EnsureMirror();
        // The mirror moved to another copy of the same bow: the active set takes its unique ID (research R1).
        void OnMirrorCopyChanged(std::uint32_t formID, std::uint16_t uniqueID);
        // The set's bow is in the inventory, with the right copy when its unique ID is set (research R2).
        [[nodiscard]] bool IsAvailable(std::size_t i);

        // A wheel choice made while the bow mode is still active or exiting: applied when the mode is inactive
        // (FR-017, research R6). A new choice replaces the pending one.
        void RequestWheelActivate(std::size_t i);
        // Once per frame: N changes (research R4) and the pending wheel choice.
        void OnFrame();

        // Load: the sets of a save (an old save without sets becomes set 1, FR-008), then the mirror.
        void LoadFromPrefs(const IntegratedBow::SaveBowPrefs& prefs);
        void FromPrefs(const IntegratedBow::SaveBowPrefs& prefs);
        [[nodiscard]] IntegratedBow::SaveBowPrefs ToPrefs();
        // New game, or a save with no entry: every set empty, set 1 active.
        void Reset();

        // Pure: the active set after N changes. Kept when < count; else the first set < count with a bow; else 0.
        [[nodiscard]] std::uint8_t ActiveAfterCountChange(const std::array<BowSet, kMaxSets>& sets, std::uint8_t active,
                                                          int count);
    }
}
