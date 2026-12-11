#include "UI/UI_IntegratedBow.h"

#include <algorithm>
#include <array>

#include "Config/Config.h"
#include "Input/HotkeyCombo.h"
#include "Input/InputHandler.h"
#include "PCH.h"
#include "Patchs/HiddenItemsPatch.h"
#include "SKSEMenuFramework.h"
#include "UI/HudStyle.h"
#include "UI/HudTab.h"
#include "UI/Strings.h"

using IntegratedBow::BowMode;
using IntegratedBow::GetBowConfig;

namespace ImGui = ImGuiMCP;
using ImGuiMCP::ImVec2;

namespace {
    bool g_pending = false;  // NOSONAR
    using enum IntegratedBow::BowMode;

    struct CaptureState {
        std::atomic<int>* field{nullptr};
        bool active{false};
    };

    CaptureState g_capture{};  // NOSONAR

    IntegratedBow::BowMode GetModeFromConfig(IntegratedBow::BowConfig const& cfg) {
        return cfg.mode.load(std::memory_order_relaxed);
    }

    void DrawPendingApplyBar(IntegratedBow::BowConfig const& cfg) {
        constexpr float kButtonWidth = 160.0f;

        const ImGui::ImVec2 region = ImGui::GetContentRegionAvail();
        const float rightEdge = ImGui::GetCursorPosX() + region.x;
        ImGui::SetCursorPosX(rightEdge - kButtonWidth);

        ImGui::BeginDisabled(!g_pending);
        if (ImGui::Button(IntegratedBow::Strings::Get("Item_Apply", "Apply changes").c_str(),
                          ImVec2{kButtonWidth, 0.0f})) {
            cfg.Save();
            IntegratedBow::Hud::Style::Save();

            BowInput::SetMode(std::to_underlying(cfg.mode.load(std::memory_order_relaxed)));
            BowInput::SetBindings(cfg.activation, cfg.popup);

            HiddenItemsPatch::SetEnabled(cfg.hideEquippedFromJsonPatch);

            g_pending = false;
        }
        ImGui::EndDisabled();
    }

    void DrawModeSection(IntegratedBow::BowConfig& cfg, bool& dirty) {
        BowMode mode = GetModeFromConfig(cfg);

        int modeIndex = 0;
        switch (mode) {
            case Hold:
                modeIndex = 0;
                break;
            case Press:
                modeIndex = 1;
                break;
            case Smart:
                modeIndex = 2;
                break;
        }

        const auto& lblMode = IntegratedBow::Strings::Get("Item_InputMode", "Bow mode");
        const auto& lblHold = IntegratedBow::Strings::Get("Item_InputMode_Hold", "Hold");
        const auto& lblPress = IntegratedBow::Strings::Get("Item_InputMode_Press", "Press");
        const auto& lblSmart = IntegratedBow::Strings::Get("Item_InputMode_Smart", "Smart (click / hold)");

        const std::array<const char*, 3> items = {lblHold.c_str(), lblPress.c_str(), lblSmart.c_str()};

        ImGui::SetNextItemWidth(220.0f);
        if (ImGui::Combo(lblMode.c_str(), &modeIndex, items.data(), static_cast<int>(items.size()))) {
            BowMode newMode = Hold;
            if (modeIndex == 1) {
                newMode = Press;
            } else if (modeIndex == 2) {
                newMode = Smart;
            }

            cfg.mode.store(newMode, std::memory_order_relaxed);
            dirty = true;
        }
    }

    void DrawAutoDrawAndDelaySection(IntegratedBow::BowConfig& cfg, bool& dirty) {
        if (bool autoDraw = cfg.autoDrawEnabled.load(std::memory_order_relaxed); ImGui::Checkbox(
                IntegratedBow::Strings::Get("Item_AutoDrawEnabled", "Auto draw arrow").c_str(), &autoDraw)) {
            cfg.autoDrawEnabled.store(autoDraw, std::memory_order_relaxed);
            dirty = true;
        }

        if (ImGui::IsItemHovered()) {
            ImGui::SetTooltip(
                "%s", IntegratedBow::Strings::Get(
                          "Item_AutoDrawEnabled_Tip",
                          "If enabled, the bow will automatically start drawing an arrow while holding the hotkey.")
                          .c_str());
        }

        float delaySec = cfg.sheathedDelaySeconds.load(std::memory_order_relaxed);
        ImGui::SetNextItemWidth(150.0f);

        if (ImGui::InputFloat(IntegratedBow::Strings::Get("Item_sheathedDelay", "S delay (s)").c_str(), &delaySec, 0.1f,
                              1.0f, "%.2f")) {
            if (delaySec < 0.0f) {
                delaySec = 0.0f;
            }
            cfg.sheathedDelaySeconds.store(delaySec, std::memory_order_relaxed);
            dirty = true;
        }

        if (ImGui::IsItemHovered()) {
            ImGui::SetTooltip(
                "%s", IntegratedBow::Strings::Get(
                          "Item_sheathedDelay_Tip",
                          "Time in seconds after releasing the key (in hold mode) for the weapon to be sheathed.")
                          .c_str());
        }
    }

    // Spec 007 (FR-002, contract savebows-json.md "Aba General"): how many sets the popup and the wheel show. The tab
    // only writes the number; the main thread applies it (research R4).
    void DrawSetCountSection(IntegratedBow::BowConfig& cfg, bool& dirty) {
        int count = cfg.setCount.load(std::memory_order_relaxed);
        ImGui::SetNextItemWidth(150.0f);
        if (ImGui::InputInt(IntegratedBow::Strings::Get("General_SetCount_Label", "Number of sets").c_str(), &count, 1,
                            1)) {
            count = std::clamp(count, IntegratedBow::kMinSets, IntegratedBow::kMaxSets);
            if (count != cfg.setCount.load(std::memory_order_relaxed)) {
                cfg.setCount.store(count, std::memory_order_relaxed);
                dirty = true;
            }
        }
        if (ImGui::IsItemHovered()) {
            ImGui::SetTooltip("%s", IntegratedBow::Strings::Get(
                                        "General_SetCount_Tip",
                                        "How many bow and arrow sets the inventory popup and the wheel show (1 to 8). "
                                        "Sets beyond this number are kept and come back if you raise it.")
                                        .c_str());
        }
    }

    // One combo field (spec 006, FR-022a): a typed value goes through the device check; "Cap" captures an input of
    // the field's device only.
    void DrawInputWithCapture(std::atomic<int>& field, BowInput::CaptureDevice dev, bool& dirty) {
        ImGui::PushID(static_cast<void*>(&field));

        int v = field.load(std::memory_order_relaxed);

        ImGui::SetNextItemWidth(70.0f);
        if (ImGui::InputInt("##val", &v, 0, 0)) {
            v = dev == BowInput::CaptureDevice::Gamepad ? BowInput::SanitizeGpIndex(v) : BowInput::SanitizeKb(v);
            field.store(v, std::memory_order_relaxed);
            dirty = true;
        }

        ImGui::SameLine();

        const bool isActive = g_capture.active && g_capture.field == &field;

        if (isActive) {
            if (int code = BowInput::PollCapturedHotkey(); code != -1) {
                field.store(code, std::memory_order_relaxed);
                dirty = true;

                g_capture = {};
                BowInput::SetCaptureModeActive(false);
            }

            ImGui::TextDisabled("...");
            ImGui::SameLine();

            if (ImGui::SmallButton("X")) {
                g_capture = {};
                BowInput::CancelHotkeyCapture();
                BowInput::SetCaptureModeActive(false);
            }
        } else {
            // Read the state once: clicking "Cap" sets g_capture.active, and re-checking it after the button would
            // call EndDisabled without a matching BeginDisabled, unbalancing ImGui's stack and fading the menu.
            const bool otherCaptureActive = g_capture.active;
            if (otherCaptureActive) ImGui::BeginDisabled(true);

            if (ImGui::SmallButton("Cap")) {
                g_capture = {&field, true};
                BowInput::RequestHotkeyCapture(dev);
                BowInput::SetCaptureModeActive(true);
            }

            if (otherCaptureActive) ImGui::EndDisabled();
        }

        ImGui::PopID();
    }

    void DrawComboRow(const char* label, std::array<std::atomic<int>, 3>& fields, BowInput::CaptureDevice dev,
                      bool& dirty) {
        ImGui::TextUnformatted(label);
        for (std::size_t i = 0; i < fields.size(); ++i) {
            ImGui::SameLine(i == 0 ? 170.0f : 0.0f, i == 0 ? -1.0f : 18.0f);
            DrawInputWithCapture(fields[i], dev, dirty);
        }
    }

    // Spec 006 (FR-022, FR-022b): each hotkey has a keyboard/mouse combo and a gamepad combo.
    void DrawHotkeyBlock(const std::string& title, IntegratedBow::ComboConfig& combo, bool& dirty) {
        ImGui::SeparatorText(title.c_str());
        DrawComboRow(IntegratedBow::Strings::Get("Item_ComboKeyboard", "Keyboard / mouse").c_str(), combo.kb,
                     BowInput::CaptureDevice::KeyboardMouse, dirty);
        DrawComboRow(IntegratedBow::Strings::Get("Item_ComboGamepad", "Gamepad").c_str(), combo.gp,
                     BowInput::CaptureDevice::Gamepad, dirty);
        ImGui::Spacing();
    }

    void DrawHotkeysSection(IntegratedBow::BowConfig& cfg, bool& dirty) {
        DrawHotkeyBlock(IntegratedBow::Strings::Get("Item_ActivationHotkey", "Bow mode hotkey"), cfg.activation, dirty);
        DrawHotkeyBlock(IntegratedBow::Strings::Get("Item_PopupHotkey", "Choose popup hotkey (inventory)"), cfg.popup,
                        dirty);

        // FR-024: the same keys on the same device.
        if (BowInput::ComboSameKeys(cfg.popup.Kb(), cfg.activation.Kb()) ||
            BowInput::ComboSameKeys(BowInput::Combo{cfg.popup.Gp()}, BowInput::Combo{cfg.activation.Gp()})) {
            ImGui::TextColored(ImGui::ImVec4{1.0f, 0.6f, 0.2f, 1.0f}, "%s",
                               IntegratedBow::Strings::Get(
                                   "Item_HotkeyConflict",
                                   "The popup hotkey is the same as the bow mode hotkey on the same device: in "
                                   "the inventory it opens the popup and Quick Choose does not run.")
                                   .c_str());
            ImGui::Spacing();
        }

        ImGui::TextDisabled(
            "%s", IntegratedBow::Strings::Get("Item_InputComboTip",
                                              "All inputs different from -1 must be held together at the same time.")
                      .c_str());

        ImGui::Spacing();

        ImGui::TextDisabled("%s", IntegratedBow::Strings::Get(
                                      "Item_InputGeneralTip",
                                      "Press 'Cap' to capture. Keyboard fields accept keyboard and mouse; gamepad "
                                      "fields accept gamepad buttons only. -1 disables.")
                                      .c_str());
    }

    void DrawGeneralTab(IntegratedBow::BowConfig& cfg, bool& dirty) {
        DrawModeSection(cfg, dirty);

        ImGui::Spacing();
        ImGui::Separator();
        ImGui::Spacing();

        DrawAutoDrawAndDelaySection(cfg, dirty);

        ImGui::Spacing();
        ImGui::Separator();
        ImGui::Spacing();

        DrawSetCountSection(cfg, dirty);
    }

    void DrawControlsTab(IntegratedBow::BowConfig& cfg, bool& dirty) { DrawHotkeysSection(cfg, dirty); }

    void DrawHudTab(bool& dirty) { IntegratedBow::Hud::Tab::Draw(dirty); }

    void DrawPatchesTab(IntegratedBow::BowConfig& cfg, bool& dirty) {
        if (bool hideFromJson = cfg.hideEquippedFromJsonPatch; ImGui::Checkbox(
                IntegratedBow::Strings::Get("Item_HideEquippedJsonPatch", "Hide extra equipped items from JSON list")
                    .c_str(),
                &hideFromJson)) {
            cfg.hideEquippedFromJsonPatch = hideFromJson;
            dirty = true;
        }
        if (ImGui::IsItemHovered()) {
            ImGui::SetTooltip(
                "%s", IntegratedBow::Strings::Get("Item_HideEquippedJsonPatch_Tip",
                                                  "When enabled, items whose FormIDs are listed in HiddenEquipped.json "
                                                  "will be unequipped while the bow is active and re-equipped on exit.")
                          .c_str());
        }

        if (bool blockUnequip = cfg.BlockUnequip; ImGui::Checkbox(
                IntegratedBow::Strings::Get("Item_BlockUnequipPatch", "Block unequip of bow/ammo during bow-mode entry")
                    .c_str(),
                &blockUnequip)) {
            cfg.BlockUnequip = blockUnequip;
            dirty = true;
        }
        if (ImGui::IsItemHovered()) {
            ImGui::SetTooltip(
                "%s",
                IntegratedBow::Strings::Get(
                    "Item_BlockUnequipPatch_Tip",
                    "When enabled, the plugin will temporarily block UnequipObject calls for bows/crossbows and ammo "
                    "while "
                    "entering bow mode. This can mitigate external interference that forces the bow to be unequipped.")
                    .c_str());
        }

        if (bool skipEquipBowAnim = cfg.skipEquipBowAnimationPatch.load(std::memory_order_relaxed); ImGui::Checkbox(
                IntegratedBow::Strings::Get("Item_SkipEquipBowAnimPatch", "Skip bow equip animation").c_str(),
                &skipEquipBowAnim)) {
            cfg.skipEquipBowAnimationPatch.store(skipEquipBowAnim, std::memory_order_relaxed);
            dirty = true;
        }
        if (ImGui::IsItemHovered()) {
            ImGui::SetTooltip("%s", IntegratedBow::Strings::Get(
                                        "Item_SkipEquipBowAnimPatch_Tip",
                                        "When enabled, the plugin will set behavior graph variables to skip the equip "
                                        "animation when entering bow mode. Requires the Skip Equip Animation mod.")
                                        .c_str());
        }

        if (bool skipReturn = cfg.skipEquipReturnToMeleePatch.load(std::memory_order_relaxed);
            ImGui::Checkbox(IntegratedBow::Strings::Get("Item_SkipEquipReturnToMeleePatch",
                                                        "Skip equip animation on return to melee")
                                .c_str(),
                            &skipReturn)) {
            cfg.skipEquipReturnToMeleePatch.store(skipReturn, std::memory_order_relaxed);
            dirty = true;
        }
        if (ImGui::IsItemHovered()) {
            ImGui::SetTooltip(
                "%s",
                IntegratedBow::Strings::Get(
                    "Item_SkipEquipReturnToMelee_Tip",
                    "When enabled, the plugin will skip equip animations when restoring your previous melee weapon(s) "
                    "after exiting bow mode. Requires Skip Equip Animation.")
                    .c_str());
        }

        if (bool exclusiveHotkey = cfg.requireExclusiveHotkeyPatch.load(std::memory_order_relaxed); ImGui::Checkbox(
                IntegratedBow::Strings::Get("Item_RequireExclusiveHotkeyPatch", "Require exclusive hotkey press")
                    .c_str(),
                &exclusiveHotkey)) {
            cfg.requireExclusiveHotkeyPatch.store(exclusiveHotkey, std::memory_order_relaxed);
            dirty = true;
        }
        if (ImGui::IsItemHovered()) {
            ImGui::SetTooltip("%s",
                              IntegratedBow::Strings::Get(
                                  "Item_RequireExclusiveHotkeyPatch_Tip",
                                  "When enabled, bow mode only activates if the bow hotkey is pressed "
                                  "exclusively (no other keys/buttons held), ignoring character movement keys (WASD).")
                                  .c_str());
        }
    }
}

void __stdcall IntegratedBow_UI::DrawSettings() {
    auto& cfg = IntegratedBow::GetBowConfig();
    bool dirty = false;

    DrawPendingApplyBar(cfg);
    ImGui::Spacing();

    if (ImGui::BeginTabBar("INTEGRATEDBOW_TABS")) {
        if (ImGui::BeginTabItem(IntegratedBow::Strings::Get("Tab_General", "General").c_str())) {
            DrawGeneralTab(cfg, dirty);
            ImGui::EndTabItem();
        }

        if (ImGui::BeginTabItem(IntegratedBow::Strings::Get("Tab_Controls", "Controls").c_str())) {
            DrawControlsTab(cfg, dirty);
            ImGui::EndTabItem();
        }

        if (ImGui::BeginTabItem(IntegratedBow::Strings::Get("Tab_HUD", "HUD").c_str())) {
            DrawHudTab(dirty);
            ImGui::EndTabItem();
        }

        if (ImGui::BeginTabItem(IntegratedBow::Strings::Get("Tab_Patches", "Patches").c_str())) {
            DrawPatchesTab(cfg, dirty);
            ImGui::EndTabItem();
        }

        ImGui::EndTabBar();
    }

    if (dirty) {
        g_pending = true;
    }
}

void IntegratedBow_UI::Register() {
    if (!SKSEMenuFramework::IsInstalled()) {
        return;
    }

    SKSEMenuFramework::SetSection(IntegratedBow::Strings::Get("SectionName", "Integrated Bow"));
    SKSEMenuFramework::AddSectionItem(IntegratedBow::Strings::Get("SectionItem_Settings", "Settings"),
                                      IntegratedBow_UI::DrawSettings);
}