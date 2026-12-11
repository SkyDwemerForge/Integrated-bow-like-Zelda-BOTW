#pragma once
#include <array>
#include <cstdint>
#include <deque>
#include <optional>

#include "Input/InputState.h"
#include "PCH.h"

// Spec 006 (research R6, contract popup-input.md §2, data-model "MenuHoldState"): in the inventory, with the popup
// closed, the keys of the two hotkeys are held back for up to kInventoryHoldSec. A completed hotkey takes them (the
// menu never sees them); otherwise they reach the menu in their order. Port of Integrated Magics' MagicMenuHold, with
// one fate per unified code (keyboard, mouse and gamepad codes never overlap here).
namespace BowInput {
    inline constexpr float kInventoryHoldSec = 0.3f;

    // None = not tracked or its release was sent; Held = its press is in the queue; Handing = its press is in the
    // outbox; Passed = its press reached the menu; Consumed = its hotkey completed, its repeats and release are
    // dropped.
    enum class MenuFate : std::uint8_t { None = 0, Held, Handing, Passed, Consumed };

    struct HeldEvent {
        RE::INPUT_DEVICE device{RE::INPUT_DEVICE::kKeyboard};
        std::uint32_t rawIdCode{0};
        RE::BSFixedString userEvent{};
        float value{0.f};
        float heldSecs{0.f};
        int unifiedCode{-1};
        bool isPress{false};
        float ageSecs{0.f};
    };

    struct InventoryMenuHoldState {
        std::deque<HeldEvent> queue;
        std::deque<HeldEvent> outbox;
        std::array<MenuFate, kMaxCode> fate{};
    };

    [[nodiscard]] InventoryMenuHoldState& GetInventoryHold() noexcept;

    // Classifies this frame's button events (§2). Removes from the list the ones it holds or consumes.
    void FilterInventoryEvents(RE::InputEvent** evns, InventoryMenuHoldState& hold);
    // Consumes completed hotkeys, ages the queue and hands due events to the outbox (§2, steps 1 to 3).
    void TickInventoryHold(float dt, InventoryMenuHoldState& hold);
    // The next event to send to the menu, one per frame.
    [[nodiscard]] std::optional<HeldEvent> PopInventoryOutbox(InventoryMenuHoldState& hold);
    // Drops everything queued and resets the fates.
    void ClearInventoryHold(InventoryMenuHoldState& hold, const char* reason);
    // The popup used this key (spec 006, contract §1): its repeats and its release never reach the menu.
    void MarkConsumed(InventoryMenuHoldState& hold, int unifiedCode);
}
