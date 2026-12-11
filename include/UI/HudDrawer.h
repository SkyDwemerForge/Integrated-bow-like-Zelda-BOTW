#pragma once

#include "UI/HudSnapshot.h"
#include "UI/HudStyle.h"

// Draws the two HUD elements with the HUD's own ImGui context (spec 005, research R11, R12). Render thread only,
// between ImGui::NewFrame and ImGui::Render.
namespace IntegratedBow::Hud::Drawer {

    // Advances the fade and draws, when visible, the bow element and the arrow element with its count.
    void Draw(const HudSnapshot& snapshot, const HudStyle& style, float screenW, float screenH, float dt);
}
