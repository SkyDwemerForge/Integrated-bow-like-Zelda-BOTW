#pragma once
#include <cstdint>

#include "Input/HotkeyDetector.h"
#include "PCH.h"

namespace IntegratedBow {
    struct ComboConfig;
}

namespace BowInput {

    void ProcessBowLogic(float dt);

    void SetMode(int mode);
    // Spec 006: installs both hotkeys (keyboard codes as they are, gamepad indexes to unified codes) and resets the
    // hotkey runtime, the inventory hold and the owner resolver.
    void SetBindings(const IntegratedBow::ComboConfig& activation, const IntegratedBow::ComboConfig& popup);

    // Spec 006 (FR-022a): a capture field takes inputs of one device only. KeyboardMouse returns a scan code or
    // 256 + mouse button; Gamepad returns the button index 0..15.
    enum class CaptureDevice : std::uint8_t { KeyboardMouse, Gamepad };
    void RequestHotkeyCapture(CaptureDevice dev);
    void CancelHotkeyCapture();
    void SetCaptureModeActive(bool active);
    [[nodiscard]] int PollCapturedHotkey();
    [[nodiscard]] bool IsCaptureModeActive();

    [[nodiscard]] bool IsUnequipAllowed() noexcept;
    void BlockUnequipForMs(std::uint64_t ms) noexcept;
    void ForceAllowUnequip() noexcept;

    void HandleAnimEvent(const RE::BSAnimationGraphEvent* ev, RE::BSTEventSource<RE::BSAnimationGraphEvent>* src);
    void HandleCaptureEvents(RE::InputEvent** a_evns);
    void CancelIfPendingActive();

    [[nodiscard]] const HotkeyBinding& GetActivationBinding() noexcept;
    [[nodiscard]] const HotkeyBinding& GetPopupBinding() noexcept;
    [[nodiscard]] const HotkeyRuntime& GetHotkeyRuntime() noexcept;
    [[nodiscard]] HotkeyRuntime& GetHotkeyRuntimeMut() noexcept;
}