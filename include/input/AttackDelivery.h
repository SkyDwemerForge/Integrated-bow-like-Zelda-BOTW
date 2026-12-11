#pragma once
#include <atomic>
#include <cstdint>
#include <span>
#include <string_view>

#include "Input/Observation.h"
#include "PCH.h"

// Commands the mod hands to the game's AttackBlockHandler and what became of them
// (specs/004-auto-attack-rework/data-model.md, contracts/attack-pipeline.md).
namespace BowInput {

    enum class AttackHand : std::uint8_t { Right, Left };

    enum class AttackPhase : std::uint8_t { Press, Hold, Release };

    enum class AttackOrigin : std::uint8_t { AutoDraw, PostExit, Cancel };

    // Every reason is permanent (research R3).
    enum class NotDeliveredReason : std::uint8_t {
        None,
        HandlerUnavailable,
        HandlerDisabled,
        FightingDisabled,
        Menu,
        Paused,
        CannotProcess,
    };

    struct DeliveryOutcome {
        bool delivered = false;
        NotDeliveredReason reason = NotDeliveredReason::None;
    };

    struct AttackCommand {
        // Crescente na sessão; nunca 0 (0 = "sem comando").
        std::uint32_t id = 0;
        // Right uses "Right Attack/Block"; Left uses "Left Attack/Block".
        AttackHand hand = AttackHand::Right;
        // Hold só depois de um Press entregue da mesma mão.
        AttackPhase phase = AttackPhase::Press;
        AttackOrigin origin = AttackOrigin::AutoDraw;
        // Release only. True for the release of a Cancel command and for the release that clears the handler when the
        // auto attack stops by any path other than firing (menu, mode change, safety limit; T026).
        bool suppressRelease = false;
        // Mod frame of the delivery (BowTrace::Frame).
        std::uint64_t frame = 0;
        DeliveryOutcome delivery;
        ActionResult action;
    };

    // Hands commands straight to the game's AttackBlockHandler (research R1–R3) and links the actions the game ran to
    // them (research R5, FR-006). Main path only: every function runs inside ProcessBowLogic.
    namespace AttackDelivery {

        // Delivers cmd now. Fills cmd.frame and cmd.delivery and, when the game ran the expected action inside the
        // delivery, cmd.action (link InScope). Hold deliveries write a trace line only when traceLine is true. G1: no
        // path here uses the synthetic input queue.
        bool Deliver(AttackCommand& cmd, float heldSecs, bool traceLine = true);

        // Links the frame's observations to delivered commands still waiting for their action (an Unlinked player
        // action of the expected kind becomes LinkedLate), then closes, with kind None, every command delivered
        // before the previous frame (T022).
        void OnObservations(std::span<const Observation> observations);

        // The remembered command with this id (the last 32 delivered), or nullptr.
        [[nodiscard]] const AttackCommand* Find(std::uint32_t id) noexcept;

        // True while the command's action can still be linked (its window is open).
        [[nodiscard]] bool IsWaitingForAction(std::uint32_t id) noexcept;

        [[nodiscard]] bool HasCommandsWaitingForAction() noexcept;

        // Action expected for a command: RightAttack/LeftAttack for Press, RightRelease/LeftRelease for Release,
        // nothing for Hold.
        [[nodiscard]] std::string_view ExpectedAction(const AttackCommand& cmd) noexcept;

        // Spec 008 (contracts/graph-events.md): a graph event the mod sends to the player, with its command id.
        struct GraphCommand {
            std::uint32_t id = 0;
            bool accepted = false;
        };

        // Sends a_event to the player's graph inside a DeliveryScope with a new command id, so the graph hook records
        // it as src=mod(<id>) and a clip the graph activates synchronously is tagged with the same id. Main path only
        // (ProcessBowLogic); no AttackBlockHandler and no synthetic input queue (G1).
        GraphCommand SendGraphEvent(RE::PlayerCharacter* player, std::string_view a_event, std::string_view a_why);
    }

    // Next command id: increasing during the session and never 0.
    [[nodiscard]] inline std::uint32_t NextAttackCommandId() noexcept {
        static std::atomic<std::uint32_t> s_next{0};  // NOSONAR
        std::uint32_t id = s_next.fetch_add(1, std::memory_order_relaxed) + 1;
        if (id == 0) id = s_next.fetch_add(1, std::memory_order_relaxed) + 1;
        return id;
    }

    [[nodiscard]] constexpr std::string_view HandName(AttackHand hand) noexcept {
        return hand == AttackHand::Left ? "L" : "R";
    }

    [[nodiscard]] constexpr std::string_view PhaseName(AttackPhase phase) noexcept {
        switch (phase) {
            case AttackPhase::Hold:
                return "Hold";
            case AttackPhase::Release:
                return "Release";
            case AttackPhase::Press:
            default:
                return "Press";
        }
    }

    [[nodiscard]] constexpr std::string_view OriginName(AttackOrigin origin) noexcept {
        switch (origin) {
            case AttackOrigin::PostExit:
                return "PostExit";
            case AttackOrigin::Cancel:
                return "Cancel";
            case AttackOrigin::AutoDraw:
            default:
                return "AutoDraw";
        }
    }

    [[nodiscard]] constexpr std::string_view ReasonName(NotDeliveredReason reason) noexcept {
        switch (reason) {
            case NotDeliveredReason::HandlerUnavailable:
                return "handler-unavailable";
            case NotDeliveredReason::HandlerDisabled:
                return "handler-disabled";
            case NotDeliveredReason::FightingDisabled:
                return "fighting-disabled";
            case NotDeliveredReason::Menu:
                return "menu";
            case NotDeliveredReason::Paused:
                return "paused";
            case NotDeliveredReason::CannotProcess:
                return "cannot-process";
            case NotDeliveredReason::None:
            default:
                return "-";
        }
    }

}
