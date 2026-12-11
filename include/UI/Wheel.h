#pragma once

#include "PCH.h"

// Spec 007 (US2, US3; contract wheel-input.md): the in-game wheel of bow and arrow sets. Holding the popup hotkey
// outside menus opens it; pointing with the mouse or the right stick and releasing a key of the combo that opened it
// makes the pointed set the active one. The game keeps running; movement passes, the camera and the attacks go to the
// wheel. Main thread only (PollInputDevices hook), except MarkPreview. Draws nothing: it publishes a WheelSnapshot for
// the HUD drawer. No ImGui here.
namespace IntegratedBow::Wheel {

    [[nodiscard]] bool IsOpen();

    // Opens the wheel (contract §2). `byGamepad`: the gamepad combo opened it; releasing one of its keys chooses.
    void Open(bool byGamepad);
    // After a manual draw was cancelled (contract §5): the release of the physical attack buttons held now does not
    // reach the game, so no arrow leaves (FR-025).
    void ConsumeAttackButtons();
    // `choose`: the pointed set becomes active (contract §6), with the OK or cancel sound. Esc / Y close with the
    // cancel sound; a menu closes it silently. Never brings the bow mode back (FR-026).
    void Close(const char* reason, bool choose);

    // Wheel open: takes this frame's input (contract §3). Implemented in WheelInput.cpp.
    void FilterEvents(RE::InputEvent** evns);

    // Once per frame, after the popup: closes the wheel when a menu opens (contract §4), refreshes the sets every
    // 250 ms and publishes the WheelSnapshot.
    void OnFrame(float dt);

    // Called by the HUD tab while its Wheel section is open: shows a preview of the wheel for the next 250 ms.
    // Thread-safe.
    void MarkPreview();

    namespace detail {
        // Used by the input filter (WheelInput.cpp).
        void MovePointer(float dx, float dy);
        void SetRightStick(float x, float y);
        [[nodiscard]] bool OpenedByGamepad();
        // The release of a code whose press reached the game before the wheel opened: true once, then forgotten.
        [[nodiscard]] bool TakePassRelease(int code);
    }
}
