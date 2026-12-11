#include "State/LastEquipped.h"

#include <atomic>

#include "PCH.h"
#include "State/LoadoutRestore.h"
#include "State/SessionState.h"

namespace BowState {
    namespace {
        std::atomic<RE::FormID> g_weaponFormID{0};       // NOSONAR
        std::atomic<std::uint16_t> g_weaponUniqueID{0};  // NOSONAR
        std::atomic<std::uint64_t> g_weaponOrder{0};     // NOSONAR
        std::atomic<RE::FormID> g_ammoFormID{0};         // NOSONAR
        std::atomic<std::uint64_t> g_ammoOrder{0};       // NOSONAR
        std::atomic<std::uint64_t> g_counter{0};         // NOSONAR

        class EquipSink final : public RE::BSTEventSink<RE::TESEquipEvent> {
        public:
            static EquipSink* Get() {
                static EquipSink s;  // NOSONAR
                return &s;
            }

            RE::BSEventNotifyControl ProcessEvent(const RE::TESEquipEvent* ev,
                                                  RE::BSTEventSource<RE::TESEquipEvent>*) override {
                if (!ev || !ev->equipped || !ev->actor) return RE::BSEventNotifyControl::kContinue;
                if (ev->actor.get() != RE::PlayerCharacter::GetSingleton()) return RE::BSEventNotifyControl::kContinue;
                // The bow mode equips and unequips by itself: those are not the player's choices (data-model).
                if (IsUsingBow() || IsEquipingBow() || IsRestoringLoadout()) return RE::BSEventNotifyControl::kContinue;

                auto* form = RE::TESForm::LookupByID(ev->baseObject);
                if (!form) return RE::BSEventNotifyControl::kContinue;

                if (const auto* weap = form->As<RE::TESObjectWEAP>(); weap && (weap->IsBow() || weap->IsCrossbow())) {
                    g_weaponFormID.store(ev->baseObject, std::memory_order_relaxed);
                    g_weaponUniqueID.store(ev->uniqueID, std::memory_order_relaxed);
                    g_weaponOrder.store(++g_counter, std::memory_order_relaxed);
                    BOW_DEBUG_LOG("[LastEquipped] weapon form={:08X} uid={}", ev->baseObject, ev->uniqueID);
                } else if (form->As<RE::TESAmmo>()) {
                    g_ammoFormID.store(ev->baseObject, std::memory_order_relaxed);
                    g_ammoOrder.store(++g_counter, std::memory_order_relaxed);
                    BOW_DEBUG_LOG("[LastEquipped] ammo form={:08X}", ev->baseObject);
                }
                return RE::BSEventNotifyControl::kContinue;
            }

        private:
            EquipSink() = default;
        };
    }

    void RegisterLastEquippedSink() {
        if (auto* holder = RE::ScriptEventSourceHolder::GetSingleton()) {
            holder->AddEventSink<RE::TESEquipEvent>(EquipSink::Get());
            spdlog::info("[LastEquipped] equip sink registered");
        }
    }

    LastWeapon GetLastWeapon() noexcept {
        return {g_weaponFormID.load(std::memory_order_relaxed), g_weaponUniqueID.load(std::memory_order_relaxed),
                g_weaponOrder.load(std::memory_order_relaxed)};
    }

    LastAmmo GetLastAmmo() noexcept {
        return {g_ammoFormID.load(std::memory_order_relaxed), g_ammoOrder.load(std::memory_order_relaxed)};
    }
}
