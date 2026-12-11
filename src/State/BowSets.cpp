#include "State/BowSets.h"

#include <algorithm>

#include "Config/Config.h"
#include "PCH.h"
#include "State/ChosenBow.h"
#include "State/SessionState.h"

namespace BowState::BowSets {
    namespace {
        std::array<BowSet, kMaxSets> g_sets{};  // NOSONAR: main thread state
        std::uint8_t g_active = 0;              // NOSONAR
        std::uint8_t g_lastCount = 0;           // NOSONAR
        std::int8_t g_pendingWheelSet = -1;     // NOSONAR

        RE::TESObjectWEAP* LookupBow(std::uint32_t formID) {
            auto* weap = formID ? RE::TESForm::LookupByID<RE::TESObjectWEAP>(formID) : nullptr;
            return weap && (weap->IsBow() || weap->IsCrossbow()) ? weap : nullptr;
        }

        RE::TESAmmo* LookupAmmo(std::uint32_t formID) {
            return formID ? RE::TESForm::LookupByID<RE::TESAmmo>(formID) : nullptr;
        }

        bool Valid(std::size_t i) { return i < kMaxSets; }

        // The mirror, from the active set. `fromLoad`: the mirror's pointers belong to the previous session, so it is
        // rebuilt like the load of spec 006 did (LoadChosenBow + EnsureChosenBowInInventory) instead of ChooseBow.
        void Mirror(bool fromLoad) {
            const BowSet set = g_sets[g_active];
            auto& st = BowState::Get();

            if (auto* weap = LookupBow(set.bowFormID)) {
                if (fromLoad) {
                    BowState::LoadChosenBow(weap, set.bowUniqueID);
                    BowState::EnsureChosenBowInInventory();
                } else {
                    auto const* base = weap->As<RE::TESBoundObject>();
                    RE::ExtraDataList* extra =
                        set.bowUniqueID != 0 ? BowState::FindLiveExtraByUniqueID(base, set.bowUniqueID) : nullptr;
                    BowState::ChooseBow(weap, extra);
                }
                // The copy may have been marked or repaired while choosing it.
                const auto& cfg = IntegratedBow::GetBowConfig();
                OnMirrorCopyChanged(cfg.chosenBowFormID.load(std::memory_order_relaxed),
                                    cfg.chosenBowUniqueID.load(std::memory_order_relaxed));
            } else {
                if (fromLoad) {
                    // Pointers from the previous session: never touch them.
                    st.chosenBow = {};
                }
                // A bow whose form no longer exists (mod removed) stays in the set; only the mirror is empty.
                BowState::ClearChosenBow();
            }

            BowState::SetPreferredArrow(LookupAmmo(set.arrowFormID));
            BowState::RefreshInventoryListIfOpen();
            BOW_DEBUG_LOG("[Sets] mirror <- set {} bow={:08X} uid={} arrow={:08X} fromLoad={}", g_active + 1,
                          set.bowFormID, set.bowUniqueID, set.arrowFormID, fromLoad);
        }

        // N changed, or a save was loaded: an active set beyond N moves to the first visible set with a bow (FR-005).
        bool ApplyCount(int count) {
            if (g_active < count) return false;
            const auto before = g_active;
            g_active = ActiveAfterCountChange(g_sets, g_active, count);
            BOW_DEBUG_LOG("[Sets] count {} -> active {} (was {})", count, g_active + 1, before + 1);
            return g_active != before;
        }
    }

    std::uint8_t ActiveAfterCountChange(const std::array<BowSet, kMaxSets>& sets, std::uint8_t active, int count) {
        const int n = std::clamp(count, 1, static_cast<int>(kMaxSets));
        if (active < n) return active;
        for (int i = 0; i < n; ++i) {
            if (sets[static_cast<std::size_t>(i)].HasBow()) return static_cast<std::uint8_t>(i);
        }
        return 0;
    }

    const BowSet& At(std::size_t i) {
        static const BowSet kEmpty{};
        return Valid(i) ? g_sets[i] : kEmpty;
    }

    std::uint8_t Active() { return g_active; }

    int VisibleCount() {
        return std::clamp(IntegratedBow::GetBowConfig().setCount.load(std::memory_order_relaxed),
                          IntegratedBow::kMinSets, IntegratedBow::kMaxSets);
    }

    bool SetBow(std::size_t i, RE::TESObjectWEAP* weap, RE::ExtraDataList* extra) {
        if (!Valid(i) || !weap || !(weap->IsBow() || weap->IsCrossbow())) return false;
        auto* base = weap->As<RE::TESBoundObject>();
        BowSet next = g_sets[i];
        next.bowFormID = weap->GetFormID();
        next.bowUniqueID = BowState::EnsureUniqueID(base, extra);
        const bool changed = next != g_sets[i];
        g_sets[i] = next;
        if (i == g_active) {
            BowState::ChooseBow(weap, extra);
            const auto& cfg = IntegratedBow::GetBowConfig();
            OnMirrorCopyChanged(cfg.chosenBowFormID.load(std::memory_order_relaxed),
                                cfg.chosenBowUniqueID.load(std::memory_order_relaxed));
        }
        BOW_DEBUG_LOG("[Sets] set {} bow={:08X} uid={} changed={}", i + 1, g_sets[i].bowFormID, g_sets[i].bowUniqueID,
                      changed);
        return changed;
    }

    bool SetArrow(std::size_t i, RE::TESAmmo const* ammo) {
        if (!Valid(i) || !ammo) return false;
        const auto formID = ammo->GetFormID();
        const bool changed = g_sets[i].arrowFormID != formID;
        g_sets[i].arrowFormID = formID;
        if (i == g_active) BowState::SetPreferredArrow(ammo);
        BOW_DEBUG_LOG("[Sets] set {} arrow={:08X} changed={}", i + 1, formID, changed);
        return changed;
    }

    bool ClearBow(std::size_t i) {
        if (!Valid(i)) return false;
        const bool changed = g_sets[i].HasBow();
        g_sets[i].bowFormID = 0;
        g_sets[i].bowUniqueID = 0;
        if (i == g_active) BowState::ClearChosenBow();
        BOW_DEBUG_LOG("[Sets] set {} bow cleared changed={}", i + 1, changed);
        return changed;
    }

    bool ClearArrow(std::size_t i) {
        if (!Valid(i)) return false;
        const bool changed = g_sets[i].arrowFormID != 0;
        g_sets[i].arrowFormID = 0;
        if (i == g_active) BowState::SetPreferredArrow(nullptr);
        BOW_DEBUG_LOG("[Sets] set {} arrow cleared changed={}", i + 1, changed);
        return changed;
    }

    bool Activate(std::size_t i) {
        if (!Valid(i) || static_cast<int>(i) >= VisibleCount() || !IsAvailable(i)) {
            BOW_DEBUG_LOG("[Sets] activate {} refused (visible={}, available={})", i + 1,
                          Valid(i) && static_cast<int>(i) < VisibleCount(), Valid(i) && IsAvailable(i));
            return false;
        }
        const bool changed = g_active != i;
        g_active = static_cast<std::uint8_t>(i);
        ApplyActiveToMirror();
        BOW_DEBUG_LOG("[Sets] active set {} changed={}", i + 1, changed);
        return changed;
    }

    void ApplyActiveToMirror() { Mirror(false); }

    void EnsureMirror() {
        if (BowState::HasChosenBow()) return;
        if (!g_sets[g_active].HasBow() || !IsAvailable(g_active)) return;
        BOW_DEBUG_LOG("[Sets] mirror empty and set {} available again: rebuilding", g_active + 1);
        ApplyActiveToMirror();
    }

    void OnMirrorCopyChanged(std::uint32_t formID, std::uint16_t uniqueID) {
        auto& set = g_sets[g_active];
        if (formID == 0 || uniqueID == 0 || formID != set.bowFormID || uniqueID == set.bowUniqueID) return;
        BOW_DEBUG_LOG("[Sets] set {} copy uid {} -> {}", g_active + 1, set.bowUniqueID, uniqueID);
        set.bowUniqueID = uniqueID;
    }

    bool IsAvailable(std::size_t i) {
        if (!Valid(i) || !g_sets[i].HasBow()) return false;
        return BowState::IsBowCopyAvailable(g_sets[i].bowFormID, g_sets[i].bowUniqueID);
    }

    void RequestWheelActivate(std::size_t i) {
        if (!Valid(i)) return;
        g_pendingWheelSet = static_cast<std::int8_t>(i);
        BOW_DEBUG_LOG("[Sets] pending set {} until bow mode ends", i + 1);
    }

    void OnFrame() {
        if (!RE::PlayerCharacter::GetSingleton()) return;

        if (const int count = VisibleCount(); count != g_lastCount) {
            g_lastCount = static_cast<std::uint8_t>(count);
            if (ApplyCount(count)) ApplyActiveToMirror();
        }

        // No discard by time: the exit always ends (FR-017, research R6).
        if (g_pendingWheelSet >= 0 && !BowState::IsUsingBow() && !BowState::IsEquipingBow()) {
            const auto i = static_cast<std::size_t>(g_pendingWheelSet);
            g_pendingWheelSet = -1;
            BOW_DEBUG_LOG("[Sets] applying pending set {}", i + 1);
            Activate(i);
        }
    }

    void FromPrefs(const IntegratedBow::SaveBowPrefs& prefs) {
        g_sets = {};
        g_pendingWheelSet = -1;
        if (prefs.hasSets) {
            for (std::size_t i = 0; i < kMaxSets; ++i) {
                g_sets[i] = {prefs.sets[i].bow, prefs.sets[i].bowUniqueID, prefs.sets[i].arrow};
            }
            g_active = prefs.active < kMaxSets ? prefs.active : 0;
        } else {
            // A save of the previous version: its pair becomes set 1, active (FR-008).
            g_sets[0] = {prefs.bow, prefs.bowUniqueID, prefs.arrow};
            g_active = 0;
        }
        const int count = VisibleCount();
        g_lastCount = static_cast<std::uint8_t>(count);
        ApplyCount(count);
    }

    void LoadFromPrefs(const IntegratedBow::SaveBowPrefs& prefs) {
        FromPrefs(prefs);
        Mirror(true);
    }

    IntegratedBow::SaveBowPrefs ToPrefs() {
        IntegratedBow::SaveBowPrefs p{};
        for (std::size_t i = 0; i < kMaxSets; ++i) {
            p.sets[i] = {g_sets[i].bowFormID, g_sets[i].bowUniqueID, g_sets[i].arrowFormID};
        }
        p.active = g_active;
        p.hasSets = true;
        p.bow = g_sets[g_active].bowFormID;
        p.bowUniqueID = g_sets[g_active].bowUniqueID;
        p.arrow = g_sets[g_active].arrowFormID;
        return p;
    }

    void Reset() {
        g_sets = {};
        g_active = 0;
        g_pendingWheelSet = -1;
        g_lastCount = static_cast<std::uint8_t>(VisibleCount());
        BOW_DEBUG_LOG("[Sets] reset");
    }
}
