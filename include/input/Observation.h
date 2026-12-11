#pragma once
#include <array>
#include <cstdint>
#include <string_view>
#include <vector>

#include "Input/BowTrace.h"
#include "PCH.h"

// What the game did with a command, as seen by the engine observers (specs/004-auto-attack-rework/data-model.md).
// Observers may run on any thread: they only push into the ObservationQueue, which the main thread drains once per
// frame in ProcessBowLogic (contracts/attack-pipeline.md, G6).
namespace BowInput {

    // Fixed-size copy of a game string, so pushing an observation never allocates.
    struct FixedText {
        static constexpr std::size_t kCapacity = 64;

        std::array<char, kCapacity> chars{};
        std::uint8_t length = 0;

        void Assign(const char* text) noexcept;
        void Assign(std::string_view text) noexcept;
        [[nodiscard]] std::string_view View() const noexcept { return {chars.data(), length}; }
        [[nodiscard]] bool Empty() const noexcept { return length == 0; }
    };

    enum class ObservationKind : std::uint8_t { Action, GraphNotify, Clip, Annotation };

    // Action: mod | real | other. GraphNotify: mod(<id>) | real | external.
    enum class ObservationSource : std::uint8_t { Mod, Real, Other };

    enum class ActionKind : std::uint8_t { None, Refused, Accepted };

    enum class ActionLink : std::uint8_t { InScope, LinkedLate, Unlinked };

    enum class ClipPhase : std::uint8_t { Activate, Deactivate };

    struct ActionResult {
        ActionKind kind = ActionKind::None;
        // The BGSAction the game ran (perform-action detour, T020); named in ProcessBowLogic (ActionName).
        const RE::BGSAction* action = nullptr;
        FixedText animEvent;
        std::int32_t result = 0;
        // Unlinked is never assigned to a command, only written to the trace.
        ActionLink link = ActionLink::Unlinked;
        // True only for the release of a Cancel command (research R6).
        bool suppressed = false;
    };

    struct Observation {
        ObservationKind kind = ObservationKind::Action;
        std::uint64_t frame = 0;
        // Recorded on the thread that ran this frame's input poll. The game runs each frame's work on one of a pool
        // of threads that changes almost every frame, so there is no fixed main thread (research R10).
        bool threadIsMain = false;
        // Win32 id of the thread that recorded it (trace only; research R10).
        std::uint32_t threadId = 0;

        // Action: the command in scope (0 if Unlinked). GraphNotify: the command in scope for source Mod.
        std::uint32_t commandId = 0;
        ObservationSource source = ObservationSource::Other;

        // Action
        ActionResult action;

        // GraphNotify
        bool accepted = false;

        // Clip
        ClipPhase clipPhase = ClipPhase::Activate;

        // Annotation: same tag already recorded in the same frame (FR-009).
        bool duplicate = false;

        // GraphNotify: event. Clip: animationName. Annotation: tag.
        FixedText text;
    };

    class ObservationQueue {
    public:
        static constexpr std::size_t kCapacity = 256;

        static ObservationQueue& Get() noexcept;

        // Capacidade fixa (256). Se cheia, descarta a mais antiga e incrementa `dropped`.
        void Push(const Observation& obs) noexcept;

        // Moves every pending observation into out (cleared first) and returns how many were dropped since the last
        // drain; the dropped counter goes back to zero.
        std::uint32_t Drain(std::vector<Observation>& out);

        // Release build filter (plan, Performance Goals): the observers record the player's observations only while
        // the controllers need them. The debug build always records, for the trace.
        static void SetAcceptingPlayerObservations(bool accept) noexcept;
        [[nodiscard]] static bool IsAcceptingPlayerObservations() noexcept;

    private:
        ObservationQueue() = default;

        struct Impl;
        static Impl& State() noexcept;
    };

    // Open while the mod hands one command to the AttackBlockHandler (contracts/attack-pipeline.md, G3). Scopes do
    // not nest: a scope opened inside another is invalid and leaves the outer one in place.
    class DeliveryScope {
    public:
        static constexpr std::size_t kMaxActions = 4;

        DeliveryScope(std::uint32_t commandId, bool suppressRelease) noexcept;
        ~DeliveryScope();

        DeliveryScope(const DeliveryScope&) = delete;
        DeliveryScope& operator=(const DeliveryScope&) = delete;

        [[nodiscard]] bool Valid() const noexcept { return valid_; }

        // Actions the game ran for the player inside this scope, in order (the action runs synchronously inside
        // ProcessButton, research R5).
        [[nodiscard]] std::size_t ActionCount() const noexcept { return actionCount_; }
        [[nodiscard]] const ActionResult& Action(std::size_t i) const noexcept { return actions_[i]; }

        [[nodiscard]] static std::uint32_t CurrentCommandId() noexcept;
        [[nodiscard]] static bool SuppressRelease() noexcept;
        [[nodiscard]] static bool IsActive() noexcept;
        // Called by the action observer for an action seen inside the active scope.
        static void RecordAction(const ActionResult& result) noexcept;

    private:
        bool valid_ = false;
        std::uint32_t commandId_ = 0;
        bool suppressRelease_ = false;
        std::array<ActionResult, kMaxActions> actions_{};
        std::size_t actionCount_ = 0;
    };

    [[nodiscard]] inline std::uint64_t NowFrame() noexcept { return BowTrace::Frame(); }

    // Name used in the trace and to match actions to commands: RightAttack, RightRelease, LeftAttack, LeftRelease,
    // RightPowerAttack, LeftPowerAttack, DualAttack, or empty for any other action. Main thread only.
    [[nodiscard]] std::string_view ActionName(const RE::BGSAction* action) noexcept;

    [[nodiscard]] inline bool IsReleaseAction(const RE::BGSAction* action) noexcept {
        const auto name = ActionName(action);
        return name == "RightRelease" || name == "LeftRelease";
    }

    // Writes one observation in the format of contracts/debug-trace.md. Does nothing in the release build.
    void TraceObservation(const Observation& obs);

}
