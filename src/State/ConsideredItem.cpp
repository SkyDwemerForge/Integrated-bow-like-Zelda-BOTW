#include "State/ConsideredItem.h"

#include <cstdlib>

#include "PCH.h"
#include "State/ChosenBow.h"
#include "State/LastEquipped.h"

// Windows.h (PCH) maps GetObject to GetObjectW, which hides InventoryEntryData::GetObject.
#ifdef GetObject
    #undef GetObject
#endif

namespace BowState {
    namespace {
        ConsideredKind KindOf(const RE::TESBoundObject* base) {
            if (!base) return ConsideredKind::None;
            if (const auto* weap = base->As<RE::TESObjectWEAP>(); weap && (weap->IsBow() || weap->IsCrossbow())) {
                return ConsideredKind::Weapon;
            }
            if (base->As<RE::TESAmmo>()) return ConsideredKind::Ammo;
            return ConsideredKind::Other;
        }

        std::string NameOf(RE::TESBoundObject* base, RE::ExtraDataList* extra) {
            if (!base) return {};
            if (extra) {
                if (const char* n = extra->GetDisplayName(base); n && *n) return n;
            }
            const char* n = base->GetName();
            return n ? n : "";
        }

        RE::GPtr<RE::InventoryMenu> OpenInventory() {
            auto* ui = RE::UI::GetSingleton();
            if (!ui || !ui->IsMenuOpen(RE::InventoryMenu::MENU_NAME)) return {};
            return ui->GetMenu<RE::InventoryMenu>();
        }

        // 1. The menu's native item list: gives the exact row, so the exact copy (research R1).
        bool TryNativeList(RE::InventoryMenu& menu, ConsideredItem& out) {
            auto* list = menu.GetRuntimeData().itemList;
            if (!list) return false;
            auto* item = list->GetSelectedItem();
            if (!item || !item->data.objDesc) return false;
            auto* entry = item->data.objDesc;
            auto* base = entry->GetObject();
            if (!base) return false;

            RE::ExtraDataList* extra = nullptr;
            if (entry->extraLists) {
                for (auto* x : *entry->extraLists) {
                    if (x) {
                        extra = x;
                        break;
                    }
                }
            }
            out.base = base;
            out.extra = extra;
            out.kind = KindOf(base);
            out.source = ConsideredSource::NativeList;
            const char* n = entry->GetDisplayName();
            out.name = (n && *n) ? std::string{n} : NameOf(base, extra);
            return true;
        }

        RE::FormID TryGFxFormID(RE::GFxMovieView* movie, const char* path) {
            RE::GFxValue v;
            if (!movie->GetVariable(&v, path)) return 0;
            if (v.GetType() == RE::GFxValue::ValueType::kNumber) return static_cast<RE::FormID>(v.GetNumber());
            if (v.GetType() == RE::GFxValue::ValueType::kString) {
                const char* s = v.GetString();
                if (!s || !*s) return 0;
                char* end = nullptr;
                const auto id = static_cast<RE::FormID>(std::strtoul(s, &end, 0));
                return (end && end != s) ? id : 0;
            }
            return 0;
        }

        // 2. The selected entry's form ID in the menu movie (SkyUI and the vanilla layout), as Integrated Magics does
        // in its HoveredForm. No copy information: the extra list stays null.
        bool TryGfxPath(RE::InventoryMenu& menu, ConsideredItem& out) {
            auto* movie = menu.uiMovie.get();
            if (!movie) return false;
            RE::FormID id = TryGFxFormID(movie, "_root.Menu_mc.inventoryLists.itemList.selectedEntry.formId");
            if (!id) id = TryGFxFormID(movie, "_root.Menu_mc.itemList.selectedEntry.formId");
            if (!id) return false;
            auto* base = RE::TESForm::LookupByID<RE::TESBoundObject>(id);
            if (!base) return false;
            out.base = base;
            out.extra = nullptr;
            out.kind = KindOf(base);
            out.source = ConsideredSource::GfxPath;
            out.name = NameOf(base, nullptr);
            return true;
        }

        ConsideredItem LastWeaponItem() {
            ConsideredItem out;
            const auto last = GetLastWeapon();
            if (!last.formID) return out;
            auto* base = RE::TESForm::LookupByID<RE::TESBoundObject>(last.formID);
            if (!base) return out;
            RE::ExtraDataList* extra = last.uniqueID ? FindLiveExtraByUniqueID(base, last.uniqueID) : nullptr;
            if (!IsInPlayerInventory(base, extra)) return out;
            out.base = base;
            out.extra = extra;
            out.kind = KindOf(base);
            out.source = ConsideredSource::LastEquipped;
            out.name = NameOf(base, extra);
            return out;
        }

        ConsideredItem LastAmmoItem() {
            ConsideredItem out;
            const auto last = GetLastAmmo();
            if (!last.formID) return out;
            auto* base = RE::TESForm::LookupByID<RE::TESBoundObject>(last.formID);
            if (!base || !IsInPlayerInventory(base, nullptr)) return out;
            out.base = base;
            out.kind = KindOf(base);
            out.source = ConsideredSource::LastEquipped;
            out.name = NameOf(base, nullptr);
            return out;
        }

        void LogConsidered([[maybe_unused]] const ConsideredItem& c) {
            BOW_DEBUG_LOG("[Popup] considered={} kind={} source={}", c.name, ConsideredKindName(c.kind),
                          ConsideredSourceName(c.source));
        }
    }

    ConsideredItem ReadLastEquipped(ConsiderTarget target) {
        switch (target) {
            case ConsiderTarget::Weapon:
                return LastWeaponItem();
            case ConsiderTarget::Ammo:
                return LastAmmoItem();
            case ConsiderTarget::Any:
            default: {
                // The most recent of the two (contract popup-input.md §4).
                auto weap = LastWeaponItem();
                auto ammo = LastAmmoItem();
                if (weap.kind == ConsideredKind::None) return ammo;
                if (ammo.kind == ConsideredKind::None) return weap;
                return GetLastWeapon().order >= GetLastAmmo().order ? weap : ammo;
            }
        }
    }

    ConsideredItem ReadConsidered(ConsiderTarget target) {
        ConsideredItem out;
        if (auto menu = OpenInventory()) {
            if (TryNativeList(*menu, out) || TryGfxPath(*menu, out)) {
                LogConsidered(out);
                return out;
            }
        }
        out = ReadLastEquipped(target);
        out.source = ConsideredSource::LastEquipped;
        LogConsidered(out);
        return out;
    }

    bool IsInPlayerInventory(const RE::TESBoundObject* base, const RE::ExtraDataList* extra) {
        auto* player = RE::PlayerCharacter::GetSingleton();
        if (!player || !base) return false;
        auto inv = player->GetInventory([base](RE::TESBoundObject& obj) { return &obj == base; });
        const auto it = inv.find(const_cast<RE::TESBoundObject*>(base));
        if (it == inv.end() || it->second.first <= 0) return false;
        if (!extra) return true;
        const auto& entry = it->second.second;
        if (!entry || !entry->extraLists) return false;
        for (const auto* x : *entry->extraLists) {
            if (x == extra) return true;
        }
        return false;
    }

    const char* ConsideredKindName(ConsideredKind k) noexcept {
        switch (k) {
            case ConsideredKind::Weapon:
                return "Weapon";
            case ConsideredKind::Ammo:
                return "Ammo";
            case ConsideredKind::Other:
                return "Other";
            case ConsideredKind::None:
            default:
                return "None";
        }
    }

    const char* ConsideredSourceName(ConsideredSource s) noexcept {
        switch (s) {
            case ConsideredSource::GfxPath:
                return "GfxPath";
            case ConsideredSource::LastEquipped:
                return "LastEquipped";
            case ConsideredSource::NativeList:
            default:
                return "NativeList";
        }
    }
}
