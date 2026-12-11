#include "Hooks.h"

#include <type_traits>

#include "HookUtil.hpp"
#include "Input/AttackDelivery.h"
#include "Input/BowTrace.h"
#include "Input/EngineObservers.h"
#include "Input/EventFilter.h"
#include "Input/HotkeyOwnerResolver.h"
#include "Input/HotkeyRuntime.h"
#include "Input/InputGate.h"
#include "Input/InputHandler.h"
#include "Input/InputState.h"
#include "Input/InventoryMenuHold.h"
#include "Input/ModeController.h"
#include "Input/ReplayState.h"
#include "Input/SyntheticInput.h"
#include "PCH.h"
#include "State/BowSets.h"
#include "State/ChosenBow.h"
#include "State/SessionState.h"
#include "UI/HudState.h"
#include "UI/Popup.h"
#include "UI/Wheel.h"

namespace {
    inline bool IsBowOrCrossbow(const RE::TESObjectWEAP* weap) {
        if (!weap) {
            return false;
        }
        return weap->IsBow() || weap->IsCrossbow();
    }

    struct EquipObjectHook {
        using Fn = void(RE::ActorEquipManager*, RE::Actor*, RE::TESBoundObject*, RE::ExtraDataList*, std::uint32_t,
                        const RE::BGSEquipSlot*, bool, bool, bool, bool);
        static inline Fn* func{nullptr};
        static void thunk(RE::ActorEquipManager* a_mgr, RE::Actor* a_actor, RE::TESBoundObject* a_object,
                          RE::ExtraDataList* a_extraData, std::uint32_t a_count, const RE::BGSEquipSlot* a_slot,
                          bool a_queueEquip, bool a_forceEquip, bool a_playSounds, bool a_applyNow) {
            auto const* player = RE::PlayerCharacter::GetSingleton();

            if (const bool isPlayer = (player && a_actor == player); isPlayer) {
                if (auto weap = a_object ? a_object->As<RE::TESObjectWEAP>() : nullptr) {
                    const bool isBowLike = IsBowOrCrossbow(weap);
                    const bool usingBow = BowState::IsUsingBow();

                    // Spec 006 (FR-026): holding the hotkey while equipping no longer chooses the bow; the popup and
                    // the Quick Choose do.
                    if (usingBow && !isBowLike) {
                        if (func) {
                            func(a_mgr, a_actor, a_object, a_extraData, a_count, a_slot, a_queueEquip, a_forceEquip,
                                 a_playSounds, a_applyNow);
                        }
                        BowState::SetUsingBow(false);

                        return;
                    }
                }
            }

            if (!func) {
                return;
            }

            func(a_mgr, a_actor, a_object, a_extraData, a_count, a_slot, a_queueEquip, a_forceEquip, a_playSounds,
                 a_applyNow);
        }

        static void Install() { Hook::stl::write_detour<EquipObjectHook>(RELOCATION_ID(37938, 38894)); }
    };

    inline std::string FormIDStr(const RE::TESForm* f) {
        return f ? fmt::format("0x{:08X}", f->GetFormID()) : std::string("null");
    }

    struct UnequipObjectHook {
        using Fn = bool(RE::ActorEquipManager*, RE::Actor*, RE::TESBoundObject*, RE::ExtraDataList*, std::uint32_t,
                        const RE::BGSEquipSlot*, bool, bool, bool, bool, const RE::BGSEquipSlot*);
        static inline Fn* func{nullptr};

        static void thunk(RE::ActorEquipManager* a_mgr, RE::Actor* a_actor, RE::TESBoundObject* a_object,
                          RE::ExtraDataList* a_extraData, std::uint32_t a_count, const RE::BGSEquipSlot* a_slot,
                          bool a_queueEquip, bool a_forceEquip, bool a_playSounds, bool a_applyNow,
                          const RE::BGSEquipSlot* a_slotToReplace) {
            bool block = false;
            auto const* player = RE::PlayerCharacter::GetSingleton();

            if (const bool isPlayer = (player && a_actor == player);
                isPlayer && !BowInput::IsUnequipAllowed() && a_object) {
                if (auto const* weap = a_object->As<RE::TESObjectWEAP>(); weap && IsBowOrCrossbow(weap)) {
                    block = true;

                } else if (auto const* ammo = a_object->As<RE::TESAmmo>()) {
                    block = true;
                }
            }

            if (block) {
                return;
            }

            if (!func) {
                return;
            }

            func(a_mgr, a_actor, a_object, a_extraData, a_count, a_slot, a_queueEquip, a_forceEquip, a_playSounds,
                 a_applyNow, a_slotToReplace);
        }

        static void Install() { Hook::stl::write_detour<UnequipObjectHook>(RELOCATION_ID(37945, 38901)); }
    };

    // Spec 006 (contract popup-input.md, order per frame): in the inventory, the open popup takes the input; with the
    // popup closed, the keys of the two hotkeys are held back (§2) and the resolver decides which one fires (§3).
    void InventoryFrame(RE::InputEvent** head, float dt) {
        static bool s_wasInInventory = false;
        static bool s_wasPopupOpen = false;

        auto* ui = RE::UI::GetSingleton();
        const bool inInventory = ui && ui->IsMenuOpen(RE::InventoryMenu::MENU_NAME);
        const bool menuFramework = BowInput::InputGate::IsMenuFrameworkWindowOpen();
        const bool capturing = BowInput::IsCaptureModeActive();

        auto& hold = BowInput::GetInventoryHold();
        auto& resolver = BowInput::GetOwnerResolver();
        const auto& popupBinding = BowInput::GetPopupBinding();
        const auto& activationBinding = BowInput::GetActivationBinding();
        const auto isDown = [](int code) {
            if (code < 0 || code >= BowInput::kMaxCode) return false;
            return BowInput::Inputs().down[static_cast<std::size_t>(code)].load(std::memory_order_relaxed);
        };

        if (inInventory && !menuFramework && !capturing) {
            if (IntegratedBow::Popup::IsOpen()) {
                if (!s_wasPopupOpen) BowInput::ClearInventoryHold(hold, "popup open");
                IntegratedBow::Popup::FilterEvents(head);
                (void)BowInput::ResolveOwners(resolver, false, dt, popupBinding, activationBinding, isDown);
            } else {
                BowInput::FilterInventoryEvents(head, hold);
                BowInput::TickInventoryHold(dt, hold);
                const auto fire = BowInput::ResolveOwners(resolver, true, dt, popupBinding, activationBinding, isDown);
                if (fire & BowInput::OwnerBit(BowInput::Owner::Popup)) {
                    IntegratedBow::Popup::OnPopupHotkey();
                } else if (fire & BowInput::OwnerBit(BowInput::Owner::Activation)) {
                    IntegratedBow::Popup::OnQuickChoose();
                }
            }
        } else {
            (void)BowInput::ResolveOwners(resolver, false, dt, popupBinding, activationBinding, isDown);
            if (s_wasInInventory && !inInventory) BowInput::ClearInventoryHold(hold, "inventory closed");
        }

        s_wasInInventory = inInventory;
        s_wasPopupOpen = IntegratedBow::Popup::IsOpen();
    }

    // Spec 007 (contract wheel-input.md §1, §2): outside menus, the popup hotkey opens the wheel of bow and arrow sets;
    // with the wheel open, it takes this frame's input. Its own resolver state, so the inventory's stays untouched; the
    // activation hotkey stays with the HotkeyDetector, with no new delay (FR-029).
    void WheelFrame(RE::InputEvent** head, float dt) {
        static BowInput::OwnerResolverState s_resolver;  // NOSONAR: main thread

        const auto& popupBinding = BowInput::GetPopupBinding();
        const auto& activationBinding = BowInput::GetActivationBinding();
        const auto isDown = [](int code) {
            if (code < 0 || code >= BowInput::kMaxCode) return false;
            return BowInput::Inputs().down[static_cast<std::size_t>(code)].load(std::memory_order_relaxed);
        };

        if (IntegratedBow::Wheel::IsOpen()) {
            (void)BowInput::ResolveOwners(s_resolver, false, dt, popupBinding, activationBinding, isDown);
            IntegratedBow::Wheel::FilterEvents(head);
            return;
        }

        // "Outside menus" includes the player states that block the activation (mounted, dialogue, kill move...).
        const bool outside = RE::PlayerCharacter::GetSingleton() && !BowInput::InputGate::IsInputBlockedByMenus() &&
                             !BowInput::IsCaptureModeActive() && !BowInput::InputGate::IsMenuFrameworkWindowOpen();
        const auto fire = BowInput::ResolveOwners(s_resolver, outside, dt, popupBinding, activationBinding, isDown);
        if (!outside || !(fire & BowInput::OwnerBit(BowInput::Owner::Popup))) return;

        // A popup hotkey that waited for a longer activation fires on its release: nothing is held, no wheel.
        const bool kbDown = BowInput::ComboDown(popupBinding.kb, isDown);
        const bool gpDown = BowInput::ComboDown(popupBinding.gp, isDown);
        if (!kbDown && !gpDown) return;

        // US3: with the bow mode active, entering or exiting, the shot is cancelled and the mode exits first.
        const bool consumeAttack = BowInput::BowModeController::Get().ExitForWheel();
        // Both combos complete in the same frame: the keyboard one (contract §2).
        IntegratedBow::Wheel::Open(gpDown && !kbDown);
        if (consumeAttack) IntegratedBow::Wheel::ConsumeAttackButtons();
        // The activation combo inside the popup one does not enter the bow mode (contract §2).
        BowInput::GetHotkeyRuntimeMut().suppressUntilReleased = true;
        IntegratedBow::Wheel::FilterEvents(head);
    }

    // Sends one held inventory event to the menu per frame, as a synthetic event of its own device.
    void ReplayInventoryOutbox() {
        if (const auto ev = BowInput::PopInventoryOutbox(BowInput::GetInventoryHold())) {
            BowInput::EnqueueReplay(ev->device, ev->rawIdCode, ev->userEvent, ev->value, ev->heldSecs);
        }
    }

    struct PollInputDevicesHook {
        using Fn = void(RE::BSTEventSource<RE::InputEvent*>*, RE::InputEvent* const*);
        static inline std::uintptr_t func{0};

        static float CalcDt() {
            using clock = std::chrono::steady_clock;
            static clock::time_point s_last = clock::now();
            const auto now = clock::now();
            float dt = std::chrono::duration<float>(now - s_last).count();
            s_last = now;
            if (dt < 0.0f || dt > 0.5f) dt = 0.0f;
            return dt;
        }

        static void thunk(RE::BSTEventSource<RE::InputEvent*>* a_dispatcher, RE::InputEvent* const* a_events) {
            BowInput::BowTrace::BeginFrame();
            const float dt = CalcDt();
            if (!a_events) {
                if (func != 0) {
                    BowInput::EngineObservers::RealInputDispatchScope realInput;
                    reinterpret_cast<Fn*>(func)(a_dispatcher, a_events);
                }
                BowInput::ProcessBowLogic(dt);
                // Spec 007: N changes and the set chosen on the wheel while the bow mode was exiting.
                BowState::BowSets::OnFrame();
                IntegratedBow::Hud::State::OnFrame();
                IntegratedBow::Popup::OnFrame(dt);
                IntegratedBow::Wheel::OnFrame(dt);
                return;
            }

            auto* player = RE::PlayerCharacter::GetSingleton();

            static bool s_prevBlocked = false;
            RE::InputEvent* head = *a_events;
            const bool blocked = BowInput::InputGate::IsInputBlockedByMenus();

            if (blocked && !s_prevBlocked) {
                BowInput::CancelIfPendingActive();
            }
            s_prevBlocked = blocked;

            BowInput::UpdateBowInputState(&head);
            BowInput::HandleCaptureEvents(&head);
            InventoryFrame(&head, dt);
            WheelFrame(&head, dt);

            if (!blocked) {
                if (player) BowInput::BowModeController::Get().ProcessSpecialEvents(&head, player);
                BowInput::FilterBowEvents(&head);
            }

            BowInput::ProcessBowLogic(dt);
            BowState::BowSets::OnFrame();
            // Spec 005: the HUD state, read-only for the bow mode (FR-025).
            IntegratedBow::Hud::State::OnFrame();
            IntegratedBow::Popup::OnFrame(dt);
            IntegratedBow::Wheel::OnFrame(dt);
            BowInput::DrainBowDeferredEvents();
            ReplayInventoryOutbox();
            head = BowState::detail::FlushSyntheticInput(head);

            RE::InputEvent* const arr[2]{head, nullptr};
            if (func != 0) {
                // Actions the game runs while handling these events are traced as src=real (spec 004, T010).
                BowInput::EngineObservers::RealInputDispatchScope realInput;
                reinterpret_cast<Fn*>(func)(a_dispatcher, arr);
            }
        }

        static void Install() {
            Hook::stl::write_call<PollInputDevicesHook>(RELOCATION_ID(67315, 68617),
                                                        REL::VariantOffset(0x7B, 0x7B, 0x81));
        }
    };

    struct PlayerAnimGraphProcessEventHook {
        using Fn = RE::BSEventNotifyControl (*)(RE::BSTEventSink<RE::BSAnimationGraphEvent>*,
                                                const RE::BSAnimationGraphEvent*,
                                                RE::BSTEventSource<RE::BSAnimationGraphEvent>*);

        static inline Fn _orig{nullptr};

        static RE::BSEventNotifyControl thunk(RE::BSTEventSink<RE::BSAnimationGraphEvent>* a_this,
                                              const RE::BSAnimationGraphEvent* a_ev,
                                              RE::BSTEventSource<RE::BSAnimationGraphEvent>* a_src) {
            const auto ret = _orig ? _orig(a_this, a_ev, a_src) : RE::BSEventNotifyControl::kContinue;
            if (a_ev) {
                BowInput::HandleAnimEvent(a_ev, a_src);
            }
            return ret;
        }

        static void Install() {
            REL::Relocation<std::uintptr_t> vtbl{RE::VTABLE_PlayerCharacter[2]};
            const std::uintptr_t orig = vtbl.write_vfunc(1, thunk);
            _orig = reinterpret_cast<Fn>(orig);
        }
    };
}

namespace Hooks {
    // Runs at kDataLoaded. The trampoline is reserved earlier, at plugin load (SKSE_PLUGIN_LOAD), because the HUD hooks
    // (spec 005) are installed there, before the game creates its D3D device.
    void Install_Hooks() {
        EquipObjectHook::Install();
        UnequipObjectHook::Install();
        PollInputDevicesHook::Install();
        PlayerAnimGraphProcessEventHook::Install();
        // Spec 004: observers of the auto attack pipeline.
        BowInput::EngineObservers::Install();

        auto& trampoline = SKSE::GetTrampoline();
        spdlog::info("[Hooks] hook space: {} / {} B used", trampoline.allocated_size(), trampoline.capacity());
    }
}