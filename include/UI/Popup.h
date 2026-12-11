#pragma once

#include "PCH.h"

// Spec 006: the choose popup in the inventory (US1, US2) and the Quick Choose (US3). Main thread only (the
// PollInputDevices hook), except MarkPreview. Draws nothing: it publishes a PopupSnapshot for the HUD drawer. No ImGui
// here.
namespace IntegratedBow::Popup {

    [[nodiscard]] bool IsOpen();

    // The popup hotkey fired in the inventory: opens the popup, or closes it when it is open.
    void OnPopupHotkey();
    // The activation hotkey fired in the inventory with the popup closed (contract popup-input.md §4).
    void OnQuickChoose();
    void Close(const char* reason);

    // Once per frame, after the HUD state: closes the popup when the inventory closes or another menu opens over it,
    // moves the cursor by the left stick, and publishes the PopupSnapshot.
    void OnFrame(float dt);

    // Popup open: takes this frame's input (contract popup-input.md §1). Implemented in PopupInput.cpp.
    void FilterEvents(RE::InputEvent** evns);

    // Called by the HUD tab while its Popup section is open: shows a preview of the popup for the next 250 ms.
    // Thread-safe.
    void MarkPreview();

    namespace detail {
        // Used by the input filter (PopupInput.cpp).
        void MoveCursor(float dx, float dy);
        void SetLeftStick(float x, float y);
        // Returns false when the action closed the popup (a choose outside every element and the hints).
        bool Choose();
        void Clear();
    }
}
