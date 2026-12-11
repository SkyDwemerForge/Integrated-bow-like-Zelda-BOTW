#pragma once
#include <atomic>
#include <cstdint>
#include <span>
#include <string_view>

#include "Input/AttackDelivery.h"
#include "Input/Observation.h"
#include "PCH.h"

// Auto Attack (the "Auto draw arrow" option) as a state machine driven by what the game confirms
// (specs/004-auto-attack-rework/data-model.md, research R11). It replaces the 400 ms watchdog and its retries.
namespace BowInput {

    enum class AutoAttackState : std::uint8_t {
        Idle,
        WaitingBow,
        Arming,
        Blocked,
        Drawn,
        Releasing,
        Cancelling,
    };

    [[nodiscard]] std::string_view AutoAttackStateName(AutoAttackState s) noexcept;

    class AutoAttackController {
    public:
        static AutoAttackController& Get() noexcept;

        // Reads the frame's observations (signals and confirmations). Call before Update.
        void OnObservations(std::span<const Observation> observations);

        // Runs the state machine once per frame, inside ProcessBowLogic (G6).
        void Update(RE::PlayerCharacter* player, float dt, bool inputBlocked);

        // Asks for a reset on the next Update (load, new game, mode change). Safe from any thread.
        void RequestReset(std::string_view why) noexcept;

        // FR-016: a real attack or block ends the control without firing. Clears the handler with a suppressed
        // release (G4) when a Press is out and moves to Cancelling until bow mode is gone. Returns the state it left.
        // Runs in the input hook, before the hotkey of the same frame is read ("the click wins").
        AutoAttackState BeginCancel();

        [[nodiscard]] AutoAttackState State() const noexcept { return state_; }

        // Not Idle.
        [[nodiscard]] bool IsControlling() const noexcept;

        // The mod is holding the attack button for the bow (Arming, Blocked or Drawn).
        [[nodiscard]] bool IsHolding() const noexcept;

        // The release build records the player's observations only while this is true (T030).
        [[nodiscard]] bool WantsObservations() const noexcept;

    private:
        AutoAttackController() = default;

        struct FrameSignals {
            bool any = false;
            std::string_view firstName;
            bool arrowAttach = false;
            bool bowReset = false;
            bool weaponSheathe = false;
        };

        void Enter(AutoAttackState next, std::string_view why);
        void LeaveToIdle(std::string_view why, bool releaseIfPressed);

        bool DeliverPress();
        // Returns false when the release did not reach the handler (menu, pause, ...).
        bool DeliverRelease(bool suppress, AttackOrigin origin = AttackOrigin::AutoDraw);
        // G8: a suppressed release the menu kept from the handler goes as soon as input is no longer blocked.
        void DeliverOwedRelease(bool inputBlocked);
        void DeliverHold(float dt);
        void EndHoldTrace();

        void UpdateWaitingBow(RE::PlayerCharacter* player);
        void UpdateArming(RE::PlayerCharacter* player);
        void UpdateBlocked(RE::PlayerCharacter* player);
        void UpdateDrawn(RE::PlayerCharacter* player, float dt);
        void UpdateReleasing(RE::PlayerCharacter* player);
        void CheckSafetyLimit(RE::PlayerCharacter* player);

        // Signals from the game state compared with the last frame (weapon state, attack state, equipping).
        void ReadStateSignals(RE::PlayerCharacter* player);

        [[nodiscard]] bool WantsDraw() const;
        [[nodiscard]] static bool IsBowReady(RE::PlayerCharacter* player);

        AutoAttackState state_ = AutoAttackState::Idle;
        std::uint32_t commandId_ = 0;
        std::uint64_t enteredAtMs_ = 0;
        std::string_view lastRefusal_;
        // Only for the trace; there is no limit on the count.
        std::uint32_t retries_ = 0;

        // The handler received a Press from the mod and no Release yet.
        bool pressDelivered_ = false;
        // A non-None attack state was seen since the Press (guards the "back to kNone" interruption).
        bool sawBowAttackState_ = false;
        // Releasing: the bow (or crossbow) reached the released states.
        bool sawReleased_ = false;
        // After a permanent refusal, a safety limit or a menu: no new draw until the hotkey is released.
        bool waitHotkeyRelease_ = false;
        // The handler still holds the mod's Press: the suppressed release was refused by a menu or the pause.
        bool releaseOwed_ = false;
        // Non-zero while a menu pauses the control (time excluded from the safety limits).
        std::uint64_t blockedSinceMs_ = 0;

        float holdSecs_ = 0.0f;
        std::uint32_t holdFrames_ = 0;
        std::uint32_t holdCommandId_ = 0;

        FrameSignals signals_;
        int lastWeaponState_ = -1;
        int lastAttackState_ = -1;
        int lastEquipping_ = -1;
        int lastUnequipping_ = -1;
        int lastHeldByGame_ = -1;

        std::atomic_bool resetRequested_{false};
    };

}
