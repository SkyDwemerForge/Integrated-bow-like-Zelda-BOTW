#pragma once

#include "DIII_API.h"
#include "PCH.h"
#include "State/BowSets.h"
#include "State/ChosenBow.h"

namespace IntegratedBow {
    // Matches the arrow of any visible set (1..N), not only the active one.
    class SelectedArrowCondition final : public DIII::ICondition {
    public:
        explicit SelectedArrowCondition(const Json::Value&) {}

        bool Match(RE::InventoryEntryData* entry) const override {
            if (!entry || !entry->GetObject()) {
                return false;
            }

            auto* ammo = entry->GetObject()->As<RE::TESAmmo>();
            if (!ammo) {
                return false;
            }

            if (ammo == BowState::GetPreferredArrow()) {
                return true;
            }

            const auto formID = ammo->GetFormID();
            const int count = BowState::BowSets::VisibleCount();
            for (int i = 0; i < count; ++i) {
                if (BowState::BowSets::At(static_cast<std::size_t>(i)).arrowFormID == formID) {
                    return true;
                }
            }
            return false;
        }
    };
}
