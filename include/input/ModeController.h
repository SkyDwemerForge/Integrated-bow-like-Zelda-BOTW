#pragma once

#include <cstdint>

#include "Input/HotkeyDetector.h"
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

    struct AttackHoldState {
        std::atomic_bool active{false};
        std::atomic<float> secs{0.0f};
        bool arrowAttachConfirmed = false;
        std::uint64_t watchdogAtMs = 0;
        std::uint8_t retryCount = 0;
    };

    enum class ExitReason : std::uint8_t { Normal, AttackOrBlock };

    enum class PostExitStage : std::uint8_t { Idle, WaitingReady, Pressed, Draining };
    enum class PostExitButton : std::uint8_t { Right, Left };
    enum class PostExitShape : std::uint8_t { Tap, Mirror };

    // Action replayed with the previous equipment after an attack or block cancels the Hold grace period.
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

        void OnHotkeyAcceptedPressed(RE::PlayerCharacter* player, bool blocked) override;
        void OnHotkeyAcceptedReleased(RE::PlayerCharacter* player, bool blocked) override;

        void UpdateSmartMode(RE::PlayerCharacter* player, float dt);
        [[nodiscard]] bool UpdateExitPending(float dt);
        void PumpAttackHold(float dt);
        void PumpPostExitAction(RE::PlayerCharacter* player, bool inputBlocked);
        [[nodiscard]] bool ShouldSwallowButton(RE::INPUT_DEVICE dev, std::uint32_t idCode, std::string_view ue) const;
        void CancelPostExitAction(std::string_view reason);

        void OnAnimEvent(std::string_view tag, RE::PlayerCharacter* player);

        void OnWeaponSheathe(RE::PlayerCharacter* player);

        void ForceImmediateExit();

        [[nodiscard]] bool IsHotkeyDown() const noexcept;
        [[nodiscard]] bool IsInHoldAutoExitDelay() const noexcept;

        ModeState& Mode() noexcept { return mode_; }
        ExitState& Exit() noexcept { return exit_; }
        AttackHoldState& AttackHold() noexcept { return attackHold_; }
        PostExitActionState& PostExitAction() noexcept { return postExitAction_; }

        const ModeState& Mode() const noexcept { return mode_; }
        const ExitState& Exit() const noexcept { return exit_; }

        void UpdateUnequipGate() noexcept;

        void CompleteExit(ExitReason reason = ExitReason::Normal);
        void ProcessSpecialEvents(RE::InputEvent* const* a_events, RE::PlayerCharacter* player);

    private:
        BowModeController() = default;

        ModeState mode_;
        ExitState exit_;
        AttackHoldState attackHold_;
        PostExitActionState postExitAction_;

        void OnKeyPressed(RE::PlayerCharacter* player);
        void OnKeyReleased();

        void ResetSmartState();

        static void EnterBowMode(RE::PlayerCharacter* player, RE::ActorEquipManager* equipMgr,
                                 BowState::IntegratedBowState& st);
        static void ExitBowMode(RE::PlayerCharacter* player, RE::ActorEquipManager* equipMgr,
                                BowState::IntegratedBowState& st, ExitReason reason);

        void ScheduleExitBowMode(bool waitForEquip, int delayMs);
        static void ScheduleAutoAttackDraw();

        void ResetExitState();

        static bool IsWeaponDrawn(RE::Actor const* actor);
        static void SetWeaponDrawn(RE::Actor* actor, bool drawn);
        static RE::ExtraDataList* GetPrimaryExtra(RE::InventoryEntryData const* entry);

        void UpdateExitEquipWait(float dt);
        [[nodiscard]] bool IsExitDelayReady(float dt);

        static void StartAutoAttackDraw();
        static void StopAutoAttackDraw();

        void StartGraceCancel(RE::PlayerCharacter* player, const RE::ButtonEvent* btn, std::string_view ue);
        void OnPostExitFreshPress(const RE::ButtonEvent* btn, std::string_view ue);
        [[nodiscard]] bool IsPostExitEquipmentReady(RE::PlayerCharacter* player);
        void SendPostExitButton(float buttonValue, float heldSecs) const;
        void FinishPostExitAction();
    };

}