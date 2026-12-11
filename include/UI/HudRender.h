#pragma once

// The bow HUD's own ImGui context (spec 005, research R1): a hook after the game creates its D3D device and a hook
// after each Present, at the same call sites as Integrated Magics (the two mods' thunks chain).
namespace IntegratedBow::Hud::Render {

    // Installs both hooks. Must run at plugin load (SKSE_PLUGIN_LOAD), before the game creates its D3D device:
    // installed later, the init hook would never run and the HUD would stay invisible (research R2).
    void Install();
}
