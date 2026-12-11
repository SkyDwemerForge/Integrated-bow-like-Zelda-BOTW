#pragma once
#include <cstdint>
#include <string_view>

#include "PCH.h"

namespace BowState {

    // Debug build only: logs every item-unique-ID mark in the player's inventory and how many (owner, id) pairs
    // repeat. Does nothing in release.
    void DumpInventoryUniqueIDs(std::string_view reason);

    // Debug build only: one log line per equip/unequip the bow mode performs (phase: enter, exit or restore).
    void LogEquipCall(std::string_view phase, bool equip, RE::TESBoundObject const* object, RE::ExtraDataList* extra);

    void LoadChosenBow(RE::TESObjectWEAP* bow, std::uint16_t uniqueID = 0);
    // Returns false when there was no chosen bow.
    bool ClearChosenBow();
    bool EnsureChosenBowInInventory();
    // Spec 006 (research R3): makes this copy the chosen bow, without equipping it. Choosing the bow that is already
    // chosen changes nothing (no toggle). Returns true when the choice changed.
    bool ChooseBow(RE::TESObjectWEAP* bow, RE::ExtraDataList* extra);

    RE::TESAmmo* GetPreferredArrow();
    // nullptr clears. Returns true when the preferred ammo changed.
    bool SetPreferredArrow(RE::TESAmmo const* ammo);

    // Spec 006 (FR-004a): the choice may change only outside the bow mode and outside its entry. The bow mode's exit
    // unequips the chosen bow, so changing it while the mode runs would unequip the wrong bow.
    [[nodiscard]] bool CanChangeChoice();

    // Spec 006 (FR-029): rebuilds the inventory list, if the inventory is open, so the chosen bow's mark updates now.
    // Queued as an SKSE task.
    void RefreshInventoryListIfOpen();

    [[nodiscard]] RE::ExtraDataList* FindAnyInstanceExtraForBase(RE::TESBoundObject const* base);
    // The copy of `base` in the player's inventory with this unique ID, or nullptr.
    [[nodiscard]] RE::ExtraDataList* FindLiveExtraByUniqueID(RE::TESBoundObject const* base, std::uint16_t uniqueID);
    [[nodiscard]] RE::ExtraDataList* ResolveLiveExtra(RE::TESBoundObject const* base,
                                                      RE::ExtraDataList const* candidate);
}