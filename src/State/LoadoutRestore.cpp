#include "State/LoadoutRestore.h"

#include <ranges>

#include "Config/Config.h"
#include "Input/InputHandler.h"
#include "PCH.h"
#include "Patchs/SkipEquipController.h"
#include "State/ChosenBow.h"
#include "State/SessionState.h"

// Windows.h (PCH) maps GetObject to GetObjectW, which hides BGSDefaultObjectManager::GetObject.
#ifdef GetObject
    #undef GetObject
#endif

namespace BowState {
    namespace {

        std::atomic_bool g_restoringLoadout{false};  // NOSONAR

        struct ScopedRestoring {
            ScopedRestoring() { g_restoringLoadout.store(true, std::memory_order_relaxed); }
            ~ScopedRestoring() { g_restoringLoadout.store(false, std::memory_order_relaxed); }
            ScopedRestoring(const ScopedRestoring&) = delete;
            ScopedRestoring& operator=(const ScopedRestoring&) = delete;
        };

        constexpr std::uint64_t kSkipReturnFallbackDisableMs = 1000;
        constexpr std::uint64_t kSkipReturnDisableAfterMs = 200;

        struct ScopedSkipEquipReturn {
            bool enabled{false};

            ScopedSkipEquipReturn(bool en, RE::PlayerCharacter* pc) : enabled(en) {
                if (enabled) IntegratedBow::SkipEquipController::EnableAndArmDisable(pc, kSkipReturnFallbackDisableMs);
            }

            ~ScopedSkipEquipReturn() {
                if (enabled) IntegratedBow::SkipEquipController::ArmDisable(kSkipReturnDisableAfterMs);
            }
        };

        bool IsSpellForm(RE::TESForm const* form) noexcept { return form && form->Is(RE::FormType::Spell); }

        // Spells are not inventory items: they come back through EquipSpell, after the inventory items.
        void EquipPrevSpells(RE::PlayerCharacter* player, RE::ActorEquipManager* equipMgr,
                             RE::TESBoundObject* rightBase, RE::TESBoundObject* leftBase) {
            auto* rightSpell = IsSpellForm(rightBase) ? rightBase->As<RE::SpellItem>() : nullptr;
            auto* leftSpell = IsSpellForm(leftBase) ? leftBase->As<RE::SpellItem>() : nullptr;
            if (!rightSpell && !leftSpell) return;

            auto const* dom = RE::BGSDefaultObjectManager::GetSingleton();
            auto* eitherHand = dom ? dom->GetObject<RE::BGSEquipSlot>(RE::DEFAULT_OBJECT::kEitherHandEquip) : nullptr;
            auto* rightHand = dom ? dom->GetObject<RE::BGSEquipSlot>(RE::DEFAULT_OBJECT::kRightHandEquip) : nullptr;
            auto* leftHand = dom ? dom->GetObject<RE::BGSEquipSlot>(RE::DEFAULT_OBJECT::kLeftHandEquip) : nullptr;

            bool bothHandsDone = false;
            const auto equipOne = [&](RE::SpellItem* spell, bool isLeft) {
                if (!spell) return;
                [[maybe_unused]] const char* hand = isLeft ? "left" : "right";

                if (!player->HasSpell(spell)) {
                    BOW_DEBUG_LOG("[Equip] restore spell hand={} form={:08X} name='{}' result=not-known", hand,
                                  spell->GetFormID(), spell->GetName());
                    return;
                }

                // A one-hand spell uses the "either hand" slot; anything else (a ritual spell) takes both hands
                // and is equipped once with its own slot.
                auto* spellSlot = spell->GetEquipSlot();
                if (spellSlot && spellSlot != eitherHand) {
                    if (bothHandsDone) return;
                    bothHandsDone = true;
                    BOW_DEBUG_LOG("[Equip] restore spell hand=both form={:08X} name='{}' result=equipped",
                                  spell->GetFormID(), spell->GetName());
                    equipMgr->EquipSpell(player, spell, spellSlot);
                    return;
                }

                BOW_DEBUG_LOG("[Equip] restore spell hand={} form={:08X} name='{}' result=equipped", hand,
                              spell->GetFormID(), spell->GetName());
                equipMgr->EquipSpell(player, spell, isLeft ? leftHand : rightHand);
            };

            equipOne(rightSpell, false);
            equipOne(leftSpell, true);
        }

        bool IsHandReady(RE::PlayerCharacter* player, RE::TESBoundObject* desired, bool leftHand) {
            if (!player) return false;
            auto* cur = player->GetEquippedObject(leftHand);
            auto const* curBase = cur ? cur->As<RE::TESBoundObject>() : nullptr;
            return desired ? curBase == desired : curBase == nullptr;
        }

    }

    void CaptureWornArmorSnapshot(std::vector<ExtraEquippedItem>& out) {
        out.clear();
        auto* player = RE::PlayerCharacter::GetSingleton();
        if (!player) return;

        auto inventory = player->GetInventory([](RE::TESBoundObject&) { return true; });
        for (auto const& [obj, data] : inventory) {
            auto* armor = obj->As<RE::TESObjectARMO>();
            if (!armor) continue;
            auto const* entry = data.second.get();
            if (!entry || !entry->extraLists) continue;
            for (auto* extra : *entry->extraLists) {
                if (!extra) continue;
                const bool worn = extra->HasType(RE::ExtraDataType::kWorn);
                const bool wornLeft = extra->HasType(RE::ExtraDataType::kWornLeft);
                if (worn || wornLeft) out.push_back({armor->As<RE::TESBoundObject>(), extra});
            }
        }
    }

    std::vector<ExtraEquippedItem> DiffArmorSnapshot(const std::vector<ExtraEquippedItem>& before,
                                                     const std::vector<ExtraEquippedItem>& after) {
        std::vector<ExtraEquippedItem> removed;
        for (auto const& b : before) {
            const bool stillWorn =
                std::ranges::any_of(after, [&](auto const& a) { return a.base == b.base && a.extra == b.extra; });
            if (!stillWorn) removed.push_back(b);
        }
        return removed;
    }

    void ReequipPrevExtraEquipped(RE::Actor* actor, RE::ActorEquipManager* equipMgr) {
        if (!actor || !equipMgr) return;
        auto& st = Get();
        for (auto const& item : st.prevExtraEquipped) {
            if (!item.base) continue;
            const bool isArmor = (item.base->GetFormType() == RE::FormType::Armor);
            const bool queue = false;
            const bool force = !isArmor;
            const bool applyNow = isArmor;
            LogEquipCall("restore", true, item.base, item.extra);
            equipMgr->EquipObject(actor, item.base, item.extra, 1, nullptr, queue, force, true, applyNow);
        }
        st.prevExtraEquipped.clear();
    }

    void AppendPrevExtraEquipped(const ExtraEquippedItem& item) { Get().prevExtraEquipped.push_back(item); }

    bool ContainsPrevExtraEquipped(const ExtraEquippedItem& item) {
        return std::ranges::any_of(Get().prevExtraEquipped,
                                   [&](auto const& e) { return e.base == item.base && e.extra == item.extra; });
    }

    void ApplyHiddenItemsPatch(RE::PlayerCharacter* player, RE::ActorEquipManager* equipMgr,
                               const std::vector<RE::FormID>& hiddenFormIDs) {
        if (!player || !equipMgr || hiddenFormIDs.empty()) return;

        auto inventory = player->GetInventory([](RE::TESBoundObject&) { return true; });
        for (auto const& [obj, data] : inventory) {
            auto* armor = obj->As<RE::TESObjectARMO>();
            if (!armor) continue;
            if (!std::ranges::binary_search(hiddenFormIDs, armor->GetFormID())) continue;
            auto const* entry = data.second.get();
            if (!entry || !entry->extraLists) continue;
            for (auto* extra : *entry->extraLists) {
                if (!extra) continue;
                const bool worn = extra->HasType(RE::ExtraDataType::kWorn);
                const bool wornLeft = extra->HasType(RE::ExtraDataType::kWornLeft);
                if (!worn && !wornLeft) continue;
                ExtraEquippedItem item{armor->As<RE::TESBoundObject>(), extra};
                if (ContainsPrevExtraEquipped(item)) continue;
                LogEquipCall("enter", false, item.base, item.extra);
                equipMgr->UnequipObject(player, item.base, item.extra, 1, nullptr, true, true, true, false, nullptr);
                AppendPrevExtraEquipped(item);
            }
        }
    }

    void RestorePrevWeaponsAndAmmo(RE::PlayerCharacter* player, RE::ActorEquipManager* equipMgr,
                                   IntegratedBowState& st) {
        if (!player || !equipMgr) return;
        const ScopedRestoring restoring;

        auto const& cfg = IntegratedBow::GetBowConfig();

        const auto hasSpell = [&] {
            const auto isSpell = [](RE::TESForm const* obj) {
                if (!obj) return false;
                return obj->Is(RE::FormType::Spell) || obj->Is(RE::FormType::Shout) || obj->Is(RE::FormType::Scroll);
            };
            return isSpell(st.prevRight.base) || isSpell(st.prevLeft.base);
        };

        const bool doSkipReturn = cfg.skipEquipReturnToMeleePatch.load(std::memory_order_relaxed) && !hasSpell();
        ScopedSkipEquipReturn skipGuard(doSkipReturn, player);

        BowInput::ForceAllowUnequip();

        auto* rightBase = st.prevRight.base;
        auto* rightExtra = st.prevRight.extra;

        if (!rightBase && st.prevRightFormID != 0) {
            if (auto* form = RE::TESForm::LookupByID<RE::TESBoundObject>(st.prevRightFormID)) {
                rightBase = form;
                rightExtra = IsSpellForm(form) ? nullptr : FindAnyInstanceExtraForBase(form);
            }
        }
        const bool rightIsItem = rightBase && !IsSpellForm(rightBase);
        if (rightIsItem) {
            if (rightExtra) {
                if (auto* live = ResolveLiveExtra(rightBase, rightExtra))
                    rightExtra = live;
                else
                    rightExtra = FindAnyInstanceExtraForBase(rightBase);
            }
            LogEquipCall("restore", true, rightBase, rightExtra);
            equipMgr->EquipObject(player, rightBase, rightExtra, 1, nullptr, rightExtra == nullptr, false, true, false);
        }

        auto* leftBase = st.prevLeft.base;
        auto* leftExtra = st.prevLeft.extra;

        if (!leftBase && st.prevLeftFormID != 0) {
            if (auto* form = RE::TESForm::LookupByID<RE::TESBoundObject>(st.prevLeftFormID)) {
                leftBase = form;
                leftExtra = IsSpellForm(form) ? nullptr : FindAnyInstanceExtraForBase(form);
            }
        }
        const bool leftIsItem = leftBase && !IsSpellForm(leftBase);
        if (leftIsItem) {
            if (leftExtra) {
                if (auto* live = ResolveLiveExtra(leftBase, leftExtra))
                    leftExtra = live;
                else
                    leftExtra = FindAnyInstanceExtraForBase(leftBase);
            }
            LogEquipCall("restore", true, leftBase, leftExtra);
            equipMgr->EquipObject(player, leftBase, leftExtra, 1, nullptr, leftExtra == nullptr, false, true, false);
        }

        // Spec 007 (research R6): the bow the mode equipped, not the mirror (the wheel may have changed the active set
        // since). A state from before the update has no modeBow: fall back to the mirror.
        const ChosenInstance modeBow = st.modeBow.base ? st.modeBow : st.chosenBow;

        // No inventory item replaces the bow (empty hands or only spells): take the bow off explicitly.
        if (!rightIsItem && !leftIsItem && modeBow.base) {
            LogEquipCall("restore", false, modeBow.base, modeBow.extra);
            equipMgr->UnequipObject(player, modeBow.base, modeBow.extra, 1, nullptr, true, true, true, false, nullptr);
        }

        EquipPrevSpells(player, equipMgr, rightBase, leftBase);

        if (auto* prevAmmo = st.prevAmmo) {
            LogEquipCall("restore", true, prevAmmo, nullptr);
            equipMgr->EquipObject(player, prevAmmo, nullptr, 1, nullptr, true, false, true, false);
        } else if (auto* modeAmmo = st.modeAmmo) {
            LogEquipCall("restore", false, modeAmmo, nullptr);
            equipMgr->UnequipObject(player, modeAmmo, nullptr, 1, nullptr, true, true, true, false, nullptr);
        }

        st.prevAmmo = nullptr;
        st.modeBow = {};
        st.modeAmmo = nullptr;
        st.isUsingBow = false;

        if (st.prevExtraEquipped.empty()) {
            ClearPrevWeapons();
            ClearPrevExtraEquipped();
            return;
        }

        st.pendingFinalizeExtras = true;
        st.pendingFinalizeExtrasTimer = 0.0f;
        st.pendingDesiredRight = st.prevRight.base;
        st.pendingDesiredLeft = st.prevLeft.base;
        ClearPrevWeapons();
    }

    void UpdateDeferredFinalize(RE::PlayerCharacter* player, RE::ActorEquipManager* equipMgr, float dt) {
        auto& st = Get();
        if (!st.pendingFinalizeExtras) return;

        st.pendingFinalizeExtrasTimer += dt;

        const bool rightOK = IsHandReady(player, st.pendingDesiredRight, false);
        const bool leftOK = IsHandReady(player, st.pendingDesiredLeft, true);
        const bool timedOut = st.pendingFinalizeExtrasTimer >= 2.0f;

        if (!timedOut && !(rightOK && leftOK)) return;

        ReequipPrevExtraEquipped(player, equipMgr);

        st.pendingFinalizeExtras = false;
        st.pendingFinalizeExtrasTimer = 0.0f;
        st.pendingDesiredRight = nullptr;
        st.pendingDesiredLeft = nullptr;
        ClearPrevExtraEquipped();
    }

    bool IsRestoringLoadout() noexcept { return g_restoringLoadout.load(std::memory_order_relaxed); }
}