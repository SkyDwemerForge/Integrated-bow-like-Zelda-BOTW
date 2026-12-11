#pragma once

#include <cstdint>
#include <span>

#include "Input/AttackDelivery.h"
#include "Input/HotkeyDetector.h"
#include "Input/Observation.h"
#include "Input/InputTiming.h"
#include "PCH.h"

namespace BowState {
    struct IntegratedBowState;
}

namespace BowInput {
    struct ModeState {
        bool holdMode = true;
        bool smartMode = false;
        bool smartPending = false;
        float smartTimer = 0.0f;

        bool smartImmediatePressStarted = false;
        bool smartPromotedToHold = false;
    };

    struct ExitState {
        bool pending = false;
        bool waitForEquip = false;
        float waitEquipTimer = 0.0f;
        float delayTimer = 0.0f;
        float waitEquipMax = 3.0f;
        int delayMs = 0;
    };

    enum class ExitReason : std::uint8_t { Normal, AttackOrBlock };

    enum class PostExitStage : std::uint8_t { Idle, WaitingReady, Pressed, Draining };
    enum class PostExitButton : std::uint8_t { Right, Left };
    enum class PostExitShape : std::uint8_t { Tap, Mirror };

    // Action replayed with the previous equipment after an attack or block ends bow mode (Hold with Auto Attack).
    struct PostExitActionState {
        PostExitStage stage = PostExitStage::Idle;
        PostExitButton button = PostExitButton::Right;
        PostExitShape shape = PostExitShape::Tap;

        // Physical button that cancelled the grace period: its events are swallowed until it is released.
        RE::INPUT_DEVICE srcDevice = RE::INPUT_DEVICE::kNone;
        std::uint32_t srcIdCode = 0;
        int srcUnified = -1;

        std::uint64_t startedAtMs = 0;
        std::uint64_t pressedAtMs = 0;
        std::uint64_t lastWaitLogMs = 0;

        // The weapon swap was seen in progress (equip animation or weapon state leaving kDrawn). Until then the
        // hands may already report the new weapon while the game has not started swapping it yet.
        bool sawSwap = false;
        // The game reported the equip/draw animation done (WeapEquip_Out or EnableBumper): attacks are accepted from
        // here, even though the IsEquipping graph variable stays set for ~250 ms more (log 2026-12-10 17:25).
        bool sawEquipOut = false;

        // What each hand gets back on exit (nullptr = empty hand). May be a spell.
        RE::TESBoundObject* desiredRight = nullptr;
        RE::TESBoundObject* desiredLeft = nullptr;

        // Spec 004 (T043): the game refused the Press; the next one waits for a change of state (G7).
        bool waitSignal = false;
        std::uint32_t retries = 0;
        // The handler got a Press from this action and no Release yet.
        bool handlerHeld = false;
        // Hold sequence of a Mirror (block): one command id, traced on its first and last frame.
        std::uint32_t holdCmdId = 0;
        std::uint32_t holdFrames = 0;
    };

    class BowModeController final : public IHotkeyCallbacks {
    public:
        static BowModeController& Get() noexcept;

        bool hotkeyDown = false;

        std::uint64_t fakeEnableBumperAtMs = 0;
        std::uint64_t sheathRestoreAtMs = 0;

        std::atomic_bool allowUnequip{true};
        std::atomic<std::uint64_t> allowUnequipReenableMs{0};

        std::atomic<std::uint64_t> lastHotkeyPressMs{0};

        std::atomic_bool pendingRestoreAfterSheathe{false};
        std::atomic_bool sheathRequestedByPlayer{false};

        void OnHotkeyAcceptedPressed(RE::PlayerCharacter* player, bool blocked, float heldBeforeSecs) override;
        void OnHotkeyAcceptedReleased(RE::PlayerCharacter* player, bool blocked) override;

        void UpdateSmartMode(RE::PlayerCharacter* player, float dt);
        // A hold release that happened while a menu blocked input is applied once the menu closes, if the hotkey
        // is still up. Without it, bow mode (and a drawn bow) outlives the hold.
        void ApplyReleaseHeldOverMenu(bool blocked);
        [[nodiscard]] bool UpdateExitPending(float dt);
        void PumpPostExitAction(RE::PlayerCharacter* player, bool inputBlocked);
        [[nodiscard]] bool ShouldSwallowButton(RE::INPUT_DEVICE dev, std::uint32_t idCode, std::string_view ue) const;
        void CancelPostExitAction(std::string_view reason);

        void OnAnimEvent(std::string_view tag, RE::PlayerCharacter* player);

        void OnWeaponSheathe(RE::PlayerCharacter* player);

        void ForceImmediateExit();

        // Spec 007 (contract wheel-input.md §5): the wheel opens with the bow mode active, entering or exiting. Cancels
        // the shot, then exits by the normal path (the same restore). Returns true when a manual draw was cancelled:
        // the caller then calls Wheel::ConsumeAttackButtons() so the physical release fires nothing (FR-025).
        bool ExitForWheel();

        [[nodiscard]] bool IsHotkeyDown() const noexcept;
        [[nodiscard]] bool IsInHoldAutoExitDelay() const noexcept;

        ModeState& Mode() noexcept { return mode_; }
        ExitState& Exit() noexcept { return exit_; }
        PostExitActionState& PostExitAction() noexcept { return postExitAction_; }

        const ModeState& Mode() const noexcept { return mode_; }
        const ExitState& Exit() const noexcept { return exit_; }

        void UpdateUnequipGate() noexcept;

        void CompleteExit(ExitReason reason = ExitReason::Normal);
        void ProcessSpecialEvents(RE::InputEvent* const* a_events, RE::PlayerCharacter* player);

        // Signals for the post-exit retries (same as AutoAttackController). Call before PumpPostExitAction.
        void OnObservations(std::span<const Observation> observations);

    private:
        BowModeController() = default;

        ModeState mode_;
        ExitState exit_;
        PostExitActionState postExitAction_;
        bool releasedOverMenu_ = false;
        bool postExitSignal_ = false;
        // Spec 008 (FR-009): the grace timer is stopped while the crossbow reloads (only for the trace lines).
        bool graceHeld_ = false;

        void OnKeyPressed(RE::PlayerCharacter* player);
        void OnKeyReleased();

        void ResetSmartState();

        static void EnterBowMode(RE::PlayerCharacter* player, RE::ActorEquipManager* equipMgr,
                                 BowState::IntegratedBowState& st);
        static void ExitBowMode(RE::PlayerCharacter* player, RE::ActorEquipManager* equipMgr,
                                BowState::IntegratedBowState& st, ExitReason reason);

        void ScheduleExitBowMode(bool waitForEquip, int delayMs);

        void ResetExitState();

        static bool IsWeaponDrawn(RE::Actor const* actor);
        static void SetWeaponDrawn(RE::Actor* actor, bool drawn);
        static RE::ExtraDataList* GetPrimaryExtra(RE::InventoryEntryData const* entry);

        void UpdateExitEquipWait(float dt);
        [[nodiscard]] bool IsExitDelayReady(float dt);

        void StartGraceCancel(RE::PlayerCharacter* player, const RE::ButtonEvent* btn, std::string_view ue);
        void OnPostExitFreshPress(const RE::ButtonEvent* btn, std::string_view ue);
        [[nodiscard]] bool IsPostExitEquipmentReady(RE::PlayerCharacter* player);
        // Delivers one phase of the post-exit action straight to the attack handler (spec 004, R1).
        AttackCommand SendPostExitButton(AttackPhase phase, float heldSecs, bool suppress = false);
        void EndPostExitHoldTrace();
        void FinishPostExitAction();
        // FR-016/FR-023: Hold with Auto Attack, bow mode active or in the exit grace period.
        [[nodiscard]] bool CanCancelBowMode() const;
    };

}