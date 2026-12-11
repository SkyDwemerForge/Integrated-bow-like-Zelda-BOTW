#pragma once
#include <cstdint>

#include "PCH.h"

// Spec 004 (G1): the synthetic queue only replays the player's own real input (ReplayState); the mod's attacks go
// straight to the attack handler (AttackDelivery).
namespace BowState::detail {

    [[nodiscard]] RE::ButtonEvent* MakeGenericButtonEvent(RE::INPUT_DEVICE dev, const RE::BSFixedString& userEvent,
                                                          std::uint32_t idCode, float value, float heldSecs);
    void EnqueueSyntheticAttack(RE::ButtonEvent* ev);
    void EnqueueSyntheticEvent(RE::ButtonEvent* ev);
    [[nodiscard]] RE::InputEvent* FlushSyntheticInput(RE::InputEvent* head);

}