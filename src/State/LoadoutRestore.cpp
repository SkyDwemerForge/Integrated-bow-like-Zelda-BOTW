#include "State/LoadoutRestore.h"

#include <chrono>
#include <ranges>

#include "Config/Config.h"
#include "Input/BowTrace.h"
#include "Input/InputHandler.h"
#include "Input/InputTiming.h"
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

        // Spec 009 (research R4, R9): the return's window stays open until the return watch sees the swap end, and
        // closes then (UpdateReturnWatch). A fixed 200 ms after the restore was too short for a two-hand spell, whose
        // equip clip starts ~200 ms after the exit. kSkipReturnFallbackDisableMs stays the cap.
        std::uint64_t OpenSkipEquipReturn(bool enabled, RE::PlayerCharacter* pc) {
            if (!enabled) return 0;
            return IntegratedBow::SkipEquipController::EnableAndArmDisable(pc, kSkipReturnFallbackDisableMs, "return");
        }

        bool IsSpellForm(RE::TESForm const* form) noexcept { return form && form->Is(RE::FormType::Spell); }

        // A scroll whose equip slot is not "either hand" takes both hands and is reported in both.
        bool IsTwoHandScroll(RE::TESBoundObject* base) {
            if (!base || !base->Is(RE::FormType::Scroll)) return false;
            auto const* scroll = base->As<RE::ScrollItem>();
            auto const* dom = RE::BGSDefaultObjectManager::GetSingleton();
            auto const* eitherHand =
                dom ? dom->GetObject<RE::BGSEquipSlot>(RE::DEFAULT_OBJECT::kEitherHandEquip) : nullptr;
            auto const* slot = scroll ? scroll->GetEquipSlot() : nullptr;
            return slot && slot != eitherHand;
        }

        RE::BGSEquipSlot* LeftHandSlot() {
            auto const* dom = RE::BGSDefaultObjectManager::GetSingleton();
            return dom ? dom->GetObject<RE::BGSEquipSlot>(RE::DEFAULT_OBJECT::kLeftHandEquip) : nullptr;
        }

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

        std::uint64_t NowMs() noexcept {
            using namespace std::chrono;
            return static_cast<std::uint64_t>(
                duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count());
        }

        // Spec 009: the return watch gives up after this long and logs "timeout=1".
        constexpr std::uint64_t kReturnWatchTimeoutMs = 2000;

        bool ReadGraphBool(RE::PlayerCharacter* player, const RE::BSFixedString& name) {
            bool value = false;
            return player->GetGraphVariableBool(name, value) && value;
        }

#ifdef INTEGRATEDBOW_DEBUG
        // Spec 009 trace only: the HandKind of data-model.md.
        const char* HandKindName(RE::TESBoundObject const* base, bool leftHand) {
            if (!base) return "empty";
            if (auto const* weap = base->As<RE::TESObjectWEAP>()) {
                if (weap->IsStaff()) return "staff";
                if (weap->IsTwoHandedSword() || weap->IsTwoHandedAxe() || weap->IsBow() || weap->IsCrossbow())
                    return "weapon2h";
                return "weapon1h";
            }
            if (base->Is(RE::FormType::Armor)) return leftHand ? "shield" : "other";
            if (base->Is(RE::FormType::Light)) return "torch";
            if (base->Is(RE::FormType::Scroll)) return "scroll";
            if (auto const* spell = base->As<RE::SpellItem>()) {
                auto const* dom = RE::BGSDefaultObjectManager::GetSingleton();
                auto const* eitherHand =
                    dom ? dom->GetObject<RE::BGSEquipSlot>(RE::DEFAULT_OBJECT::kEitherHandEquip) : nullptr;
                auto const* slot = spell->GetEquipSlot();
                return slot && slot != eitherHand ? "spell2h" : "spell1h";
            }
            return "other";
        }

        std::string FormText(RE::TESForm const* form) {
            return form ? fmt::format("{:08X}", form->GetFormID()) : std::string{"empty"};
        }

        int ReadGraphInt(RE::PlayerCharacter* player, const char* name) {
            int value = -1;
            return player->GetGraphVariableInt(name, value) ? value : -1;
        }
#endif

        // Spec 009 (data-model, "Observação do fim do retorno"): the end-of-return rule is the spec 003 "ready" rule.
        // A naive "hands ready and nothing equipping" check is true in the exit frame itself, before the graph moves
        // (research R4).
        void UpdateReturnWatch(RE::PlayerCharacter* player) {
            auto& st = Get();
            if (!st.returnWatchActive || !player) return;

            const auto elapsed = NowMs() - st.returnWatchStartMs;

            auto const* actorState = player->AsActorState();
            const auto weaponState = actorState ? actorState->GetWeaponState() : RE::WEAPON_STATE::kSheathed;

            static const RE::BSFixedString isEquippingVar{"IsEquipping"};
            static const RE::BSFixedString isUnequippingVar{"IsUnequipping"};
            const bool swapping = ReadGraphBool(player, isEquippingVar) || ReadGraphBool(player, isUnequippingVar) ||
                                  (st.returnWatchDrawn && weaponState != RE::WEAPON_STATE::kDrawn);
            if (swapping) st.returnWatchSawSwap = true;

            const bool rightOK = IsHandReady(player, st.returnWatchRight, false);
            // A two-handed weapon is reported in both hands (same tolerance as the spec 003 IsPostExitEquipmentReady).
            // A shield is never captured nor restored by the mod: the game re-equips it by itself (research R8, A4).
            const auto leftIsArmor = [&] {
                auto const* cur = player->GetEquippedObject(true);
                return cur && cur->Is(RE::FormType::Armor);
            };
            const bool leftOK =
                IsHandReady(player, st.returnWatchLeft, true) ||
                (!st.returnWatchLeft && st.returnWatchRight && IsHandReady(player, st.returnWatchRight, true)) ||
                (!st.returnWatchLeft && leftIsArmor());

            const bool done = elapsed >= BowInput::Timing::kPostExitMinSettleMs && rightOK && leftOK && !swapping &&
                              (st.returnWatchSawSwap || elapsed >= BowInput::Timing::kPostExitNoSwapSettleMs);
            const bool timedOut = elapsed >= kReturnWatchTimeoutMs;
            if (!done && !timedOut) return;

            // Research R4: close the return's window when the swap is over. On a timeout the cap has closed it.
            if (done && st.returnWatchSkip)
                IntegratedBow::SkipEquipController::Close(st.returnWatchSkipToken, "return-done");

            BOW_TRACE("skip-return done ms={} R={} L={} iR={} iL={} weaponState={} sawSwap={} last1h={}{}", elapsed,
                      FormText(player->GetEquippedObject(false)), FormText(player->GetEquippedObject(true)),
                      ReadGraphInt(player, "iRightHandType"), ReadGraphInt(player, "iLeftHandType"),
                      static_cast<int>(weaponState), st.returnWatchSawSwap ? 1 : 0, LastOneHandItemsText(player),
                      done ? "" : " timeout=1");

            st.returnWatchActive = false;
            st.returnWatchStartMs = 0;
            st.returnWatchRight = nullptr;
            st.returnWatchLeft = nullptr;
            st.returnWatchDrawn = false;
            st.returnWatchSawSwap = false;
            st.returnWatchSkip = false;
            st.returnWatchSkipToken = 0;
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

        // Spec 009: state at the start of the return, for the return watch.
        const auto returnStartMs = NowMs();
        auto const* startActorState = player->AsActorState();
        const bool startDrawn = startActorState && startActorState->GetWeaponState() == RE::WEAPON_STATE::kDrawn;

        // Spec 009: no exception for spells. With InstantEquipAnim the real equip clip plays and is fast-forwarded, so
        // the graph stays in sync with a spell in hand (research R1, R8).
        const bool doSkipReturn = cfg.skipEquipReturnToMeleePatch.load(std::memory_order_relaxed);
#ifdef INTEGRATEDBOW_DEBUG
        {
            const auto traceBase = [](RE::TESBoundObject* base, RE::FormID id) -> RE::TESBoundObject const* {
                if (base || id == 0) return base;
                return RE::TESForm::LookupByID<RE::TESBoundObject>(id);
            };
            BOW_TRACE("skip-return enabled={} why={} R={} L={} last1h={}", doSkipReturn ? 1 : 0,
                      doSkipReturn ? "on" : "option-off",
                      HandKindName(traceBase(st.prevRight.base, st.prevRightFormID), false),
                      HandKindName(traceBase(st.prevLeft.base, st.prevLeftFormID), true), LastOneHandItemsText(player));
        }
#endif
        const auto skipToken = OpenSkipEquipReturn(doSkipReturn, player);

        // Spec 009 (research R10): the engine keeps in lastOneHandItems the one-hand items that a two-hand spell or the
        // bow took out of the hands, and equips them again when the bow leaves, over what this return equips (Fire
        // Storm equipped after a sword and a spell came back as the sword and the spell). The return restores both
        // hands itself; after a normal swap the engine leaves the field empty too.
        auto& lastOneHandItems = player->GetInfoRuntimeData().lastOneHandItems;
        lastOneHandItems[0] = nullptr;
        lastOneHandItems[1] = nullptr;

        BowInput::ForceAllowUnequip();

        auto* rightBase = st.prevRight.base;
        auto* rightExtra = st.prevRight.extra;

        if (!rightBase && st.prevRightFormID != 0) {
            if (auto* form = RE::TESForm::LookupByID<RE::TESBoundObject>(st.prevRightFormID)) {
                rightBase = form;
                rightExtra = IsSpellForm(form) ? nullptr : FindAnyInstanceExtraForBase(form);
            }
        }

        auto* leftBase = st.prevLeft.base;
        auto* leftExtra = st.prevLeft.extra;

        if (!leftBase && st.prevLeftFormID != 0) {
            if (auto* form = RE::TESForm::LookupByID<RE::TESBoundObject>(st.prevLeftFormID)) {
                leftBase = form;
                leftExtra = IsSpellForm(form) ? nullptr : FindAnyInstanceExtraForBase(form);
            }
        }

        // Spec 009 (research R9): a two-hand scroll is captured in both hands; equip it once, with its own slot.
        const bool twoHandScroll = IsTwoHandScroll(rightBase) && leftBase == rightBase;

        const bool rightIsItem = rightBase && !IsSpellForm(rightBase);
        if (rightIsItem) {
            if (rightExtra) {
                if (auto* live = ResolveLiveExtra(rightBase, rightExtra))
                    rightExtra = live;
                else
                    rightExtra = FindAnyInstanceExtraForBase(rightBase);
            }
            auto* rightSlot = twoHandScroll ? rightBase->As<RE::ScrollItem>()->GetEquipSlot() : nullptr;
            LogEquipCall("restore", true, rightBase, rightExtra);
            equipMgr->EquipObject(player, rightBase, rightExtra, 1, rightSlot, rightExtra == nullptr, false, true,
                                  false);
        }

        const bool leftIsItem = leftBase && !IsSpellForm(leftBase);
        if (leftIsItem && !twoHandScroll) {
            if (leftExtra) {
                if (auto* live = ResolveLiveExtra(leftBase, leftExtra))
                    leftExtra = live;
                else
                    leftExtra = FindAnyInstanceExtraForBase(leftBase);
            }
            // Spec 009 (research R8, A5): without a slot the game puts a one-hand weapon in the right hand while the
            // bow still holds both, and a spell restored to the right then leaves the same weapon in both hands.
            auto* leftSlot =
                leftBase->Is(RE::FormType::Weapon) || leftBase->Is(RE::FormType::Scroll) ? LeftHandSlot() : nullptr;
            LogEquipCall("restore", true, leftBase, leftExtra);
            equipMgr->EquipObject(player, leftBase, leftExtra, 1, leftSlot, leftExtra == nullptr, false, true, false);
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

        // Spec 009: what each hand should end up holding. A spell the player no longer knows leaves its hand empty.
        const auto watchTarget = [&](RE::TESBoundObject* base) -> RE::TESBoundObject* {
            if (!IsSpellForm(base)) return base;
            auto* spell = base->As<RE::SpellItem>();
            return spell && player->HasSpell(spell) ? base : nullptr;
        };
        st.returnWatchActive = true;
        st.returnWatchStartMs = returnStartMs;
        st.returnWatchRight = watchTarget(rightBase);
        st.returnWatchLeft = watchTarget(leftBase);
        st.returnWatchDrawn = startDrawn;
        st.returnWatchSawSwap = false;
        st.returnWatchSkip = doSkipReturn;
        st.returnWatchSkipToken = skipToken;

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
        UpdateReturnWatch(player);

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

#ifdef INTEGRATEDBOW_DEBUG
    std::string LastOneHandItemsText(RE::PlayerCharacter const* player) {
        if (!player) return "empty,empty";
        auto const& items = player->GetInfoRuntimeData().lastOneHandItems;
        return FormText(items[0]) + "," + FormText(items[1]);
    }
#endif
}