#pragma once
#include <cstdint>
#include <vector>

#include "PCH.h"

namespace BowInput {

    struct BowRetainedEvent {
        // Spec 006: the device the event came from. The out-of-menu filter keeps kMouse, as before.
        RE::INPUT_DEVICE device{RE::INPUT_DEVICE::kMouse};
        std::uint32_t rawIdCode{0};
        RE::BSFixedString userEvent{};
        float value{0.0f};
        float heldSecs{0.0f};
    };

    struct BowReplayState {
        bool armed{false};
        std::uint32_t rawIdCode{0};
        RE::BSFixedString userEvent{};
        bool valueAboveHalf{false};
    };

    struct BowDeferredQueue {
        std::vector<BowRetainedEvent> retained;
        std::vector<BowRetainedEvent> deferred;
    };

    BowDeferredQueue& GetBowDeferredQueue() noexcept;
    BowReplayState& GetBowReplayState() noexcept;

    void CancelBowPending() noexcept;
    void ConfirmBowPending() noexcept;
    bool DrainOneBowDeferredEvent() noexcept;
    void ResetBowReplayState() noexcept;

    // Spec 006 (research R6): sends one held inventory event to the menu as a synthetic event of its real device.
    void EnqueueReplay(RE::INPUT_DEVICE dev, std::uint32_t rawIdCode, const RE::BSFixedString& userEvent, float value,
                       float heldSecs);
}