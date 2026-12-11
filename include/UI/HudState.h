#pragma once

// The HUD state on the game's main thread (spec 005, research R7-R10): visibility, the chosen bow, the arrow the bow
// mode will use, its count and the icon files of both. Published every frame as a HudSnapshot for the Present hook.
namespace IntegratedBow::Hud::State {

    // Called once per frame from the PollInputDevices hook (src/Hooks.cpp).
    void OnFrame();

    // Registers the container-change sink that marks the arrow count dirty. At kDataLoaded.
    void RegisterSinks();

    // Called by the menu's HUD tab every frame it is drawn: for the next 250 ms the HUD is shown as a preview, even
    // where its visibility rules or an open menu would hide it (research R10). Thread-safe.
    void MarkPreview();

    // Spec 007 (research R9): reads the N sets (availability, icons, arrow counts, names) and publishes a SetsSnapshot.
    // Main thread; called only by the popup and the wheel, when they open and every 250 ms while open. `preview`: the
    // empty sets get built-in icons and a sample count.
    void BuildSetsSnapshot(bool preview);
}
