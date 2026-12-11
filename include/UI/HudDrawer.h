#pragma once

#include "UI/HudSnapshot.h"
#include "UI/HudStyle.h"

// Draws the two HUD elements with the HUD's own ImGui context (spec 005, research R11, R12). Render thread only,
// between ImGui::NewFrame and ImGui::Render.
namespace IntegratedBow::Hud::Drawer {

    // Advances the fade and draws, when visible, the bow element and the arrow element with its count.
    void Draw(const HudSnapshot& snapshot, const HudStyle& style, float screenW, float screenH, float dt);

    // Spec 006: the choose popup (US1) over everything, and the Quick Choose message (US3). Spec 007: the popup shows
    // the N sets of `sets` on a ring.
    void DrawPopup(const PopupSnapshot& popup, const SetsSnapshot& sets, const HudStyle& style, float screenW,
                   float screenH);

    // Spec 007 (US2): the in-game wheel of bow and arrow sets, over everything.
    void DrawWheel(const WheelSnapshot& wheel, const SetsSnapshot& sets, const HudStyle& style, float screenW,
                   float screenH);
}
