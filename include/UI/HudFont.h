#pragma once

#include <imgui.h>

#include "UI/HudStyle.h"

// The font of the arrow count (spec 005, research R13). Render thread only, inside the HUD's own ImGui context.
namespace IntegratedBow::Hud::Font {

    // Reads the font file and builds the atlas. Called once, from the D3D init hook, after ImGui_ImplDX11_Init.
    void LoadFromStyle(const HudStyle& style);

    // Rebuilds the atlas when the font path or the number size changed and stayed the same for 300 ms, so dragging the
    // size slider in the HUD tab does not rebuild on every tick. Called once per frame from the Present hook, before
    // ImGui_ImplDX11_NewFrame: the atlas never changes between NewFrame and Render.
    void RebuildIfNeeded(const HudStyle& style);

    // The number font. Never null after LoadFromStyle. Holds only what the count uses (digits, "-", ".", "k").
    [[nodiscard]] ImFont* NumberFont();

    // Spec 006: the same font file with the Latin, Greek and Cyrillic letters, for the popup's texts, the Quick Choose
    // message and the activation hint. Built at a fixed size and drawn at any size. Never null after LoadFromStyle.
    [[nodiscard]] ImFont* TextFont();

    // The path of the font in use, or "default" (for the log).
    [[nodiscard]] const char* Describe();
}
