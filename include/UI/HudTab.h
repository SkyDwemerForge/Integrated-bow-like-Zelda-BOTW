#pragma once

// The HUD tab of the mod menu (spec 005, US2). Drawn through the SKSE Menu Framework (ImGuiMCP); never include
// Dear ImGui's own header in the same translation unit (research R3).
namespace IntegratedBow::Hud::Tab {

    // Draws every HUD setting, applies changes to the live style at once (the HUD previews them) and sets `dirty` so
    // the menu's "Apply changes" saves styles.ini.
    void Draw(bool& dirty);
}
