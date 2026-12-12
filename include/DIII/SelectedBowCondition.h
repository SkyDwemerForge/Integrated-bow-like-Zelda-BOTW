#pragma once

#include "DIII_API.h"
#include "PCH.h"
#include "State/BowSets.h"
#include "State/SessionState.h"

namespace IntegratedBow {
    // Matches the bow of any visible set (1..N), not only the active one. A set with a unique ID matches only that
    // copy; a set without one matches any copy of the form, as BowSets::IsAvailable does.
    class SelectedBowCondition final : public DIII::ICondition {
    public:
        explicit SelectedBowCondition(const Json::Value&) {}

        bool Match(RE::InventoryEntryData* entry) const override {
            if (!entry || !entry->GetObject()) {
                return false;
            }
            auto const* object = entry->GetObject();
            if (!object->Is(RE::FormType::Weapon)) {
                return false;
            }

            if (MatchesChosen(entry)) {
                return true;
            }

            const auto formID = object->GetFormID();
            const int count = BowState::BowSets::VisibleCount();
            for (int i = 0; i < count; ++i) {
                auto const& set = BowState::BowSets::At(static_cast<std::size_t>(i));
                if (set.bowFormID != formID) {
                    continue;
                }
                if (set.bowUniqueID == 0 || HasUniqueID(entry, set.bowUniqueID)) {
                    return true;
                }
            }
            return false;
        }

    private:
        // The mirror of the active set (spec 007), by its exact extra list.
        static bool MatchesChosen(RE::InventoryEntryData* entry) {
            auto const& st = BowState::Get();
            if (!st.chosenBow.base || !st.chosenBow.extra || entry->GetObject() != st.chosenBow.base ||
                !entry->extraLists) {
                return false;
            }
            for (auto* extra : *entry->extraLists) {
                if (extra == st.chosenBow.extra) {
                    return true;
                }
            }
            return false;
        }

        static bool HasUniqueID(RE::InventoryEntryData* entry, std::uint16_t uniqueID) {
            if (!entry->extraLists) {
                return false;
            }
            for (auto* extra : *entry->extraLists) {
                auto const* xid = extra ? extra->GetByType<RE::ExtraUniqueID>() : nullptr;
                if (xid && xid->uniqueID == uniqueID) {
                    return true;
                }
            }
            return false;
        }
    };
}
