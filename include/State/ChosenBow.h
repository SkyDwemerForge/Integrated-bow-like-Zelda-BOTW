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
    void ClearChosenBow();
    bool EnsureChosenBowInInventory();
    void SetChosenBow(RE::TESObjectWEAP* bow, RE::ExtraDataList* extra);

    RE::TESAmmo* GetPreferredArrow();
    void SetPreferredArrow(RE::TESAmmo const* ammo);

    [[nodiscard]] RE::ExtraDataList* FindAnyInstanceExtraForBase(RE::TESBoundObject const* base);
    [[nodiscard]] RE::ExtraDataList* ResolveLiveExtra(RE::TESBoundObject const* base,
                                                      RE::ExtraDataList const* candidate);
}