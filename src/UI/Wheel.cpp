#include "UI/Wheel.h"

#include <atomic>
#include <bitset>
#include <chrono>
#include <cmath>
#include <cstring>
#include <string>

#include "Input/HotkeyCombo.h"
#include "Input/HotkeyRuntime.h"
#include "Input/InputGate.h"
#include "Input/InputHandler.h"
#include "Input/InputState.h"
#include "PCH.h"
#include "State/BowSets.h"
#include "State/SessionState.h"
#include "UI/HudIcons.h"
#include "UI/HudLayout.h"
#include "UI/HudSnapshot.h"
#include "UI/HudState.h"
#include "UI/HudStyle.h"
#include "UI/Strings.h"

namespace IntegratedBow::Wheel {
    namespace {
        using Hud::Layout::Vec2;

        constexpr std::int64_t kRefreshMs = 250;
        constexpr std::int64_t kPreviewWindowMs = 250;
        constexpr float kStickDeadzone = 0.25f;
        // No slice inside this share of the ring's inner radius: releasing there changes nothing (FR-015).
        constexpr float kCenterDeadzone = 0.35f;

        struct WheelState {
            bool open{false};
            bool byGamepad{false};
            Vec2 pointer;
            int hovered{-1};
            std::bitset<BowInput::kMaxCode> passRelease;
            std::int64_t lastRefreshMs{0};
            // Ring geometry, refreshed on open and every frame.
            int count{1};
            float limit{0.f};
            float deadzone{0.f};
        };

        WheelState g_state;                          // NOSONAR: main thread state
        std::atomic<std::int64_t> g_previewAtMs{0};  // NOSONAR

        std::int64_t NowMs() {
            using Clock = std::chrono::steady_clock;
            return std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now().time_since_epoch()).count();
        }

        std::string L(std::string_view key, std::string_view fallback) { return Strings::Get(key, fallback); }

        bool KeyDown(int code) {
            if (code < 0 || code >= BowInput::kMaxCode) return false;
            return BowInput::Inputs().down[static_cast<std::size_t>(code)].load(std::memory_order_relaxed);
        }

        Hud::Layout::RingPlacement Ring(const Hud::HudStyle& st) {
            return Hud::Layout::PlaceRing(st, st.wheel.scale, st.wheel.offsetX, st.wheel.offsetY,
                                          BowState::BowSets::VisibleCount(),
                                          Hud::Screen::g_w.load(std::memory_order_relaxed),
                                          Hud::Screen::g_h.load(std::memory_order_relaxed));
        }

        void UpdateGeometry(const Hud::HudStyle& st) {
            const auto r = Ring(st);
            g_state.count = r.count;
            // One set: no ring, the pointer still moves out of the center to pick it.
            g_state.limit = r.ringRadius > 0.f ? r.ringRadius : r.extent;
            g_state.deadzone = kCenterDeadzone * r.innerRadius;
        }

        void ClampPointer() {
            auto& p = g_state.pointer;
            const float len = std::hypot(p.x, p.y);
            if (len > g_state.limit && len > 0.f) {
                const float k = g_state.limit / len;
                p.x *= k;
                p.y *= k;
            }
        }

        void UpdateHovered() {
            g_state.hovered = Hud::Layout::SliceAt(g_state.pointer, g_state.count, g_state.deadzone);
        }

        // The device of the hints: the keyboard icons for the keyboard combo; for the controller combo, the drawing of
        // the "Button icons" setting (Xbox unless PlayStation is chosen).
        Hud::HintDevice DeviceFor(const Hud::HudStyle& st, bool gamepad) {
            if (!gamepad) return Hud::HintDevice::Keyboard;
            return st.buttonIcons == Hud::ButtonIcons::PlayStation ? Hud::HintDevice::PlayStation
                                                                    : Hud::HintDevice::Xbox;
        }

        void FillTitles(Hud::WheelSnapshot& snap, const Hud::SetsSnapshot& sets) {
            const int i = snap.hovered;
            if (i < 0 || i >= sets.count || !sets.sets[static_cast<std::size_t>(i)].hasBow) {
                snap.title = L("Wheel_NoSet", "No set");
                return;
            }
            const auto& v = sets.sets[static_cast<std::size_t>(i)];
            snap.title = v.bowName;
            if (!v.available) {
                snap.subtitle = L("Wheel_Unavailable", "Bow not in the inventory");
            } else if (v.ammoFormID == 0) {
                snap.subtitle = L("Wheel_NoArrow", "Equipped arrow");
            } else {
                snap.subtitle = v.ammoName;
            }
        }

        void FillHints(Hud::WheelSnapshot& snap) {
            snap.hintUse = L("Wheel_Hint_Use", "Release: use");
            snap.hintCancel = L("Wheel_Hint_Cancel", "Cancel");
        }

        // Contract §6. Returns whether the active set changes (now or when the bow mode ends).
        bool ChooseSet(int i) {
            const auto idx = static_cast<std::size_t>(i);
            if (!BowState::BowSets::At(idx).HasBow() || !BowState::BowSets::IsAvailable(idx)) {
                BOW_DEBUG_LOG("[Wheel] set {} not selectable", i + 1);
                return false;
            }
            if (!BowState::IsUsingBow() && !BowState::IsEquipingBow()) {
                return BowState::BowSets::Activate(idx);
            }
            // The exit is still running: applied when the mode is inactive (FR-017).
            BowState::BowSets::RequestWheelActivate(idx);
            return true;
        }
    }

    bool IsOpen() { return g_state.open; }

    void Open(bool byGamepad) {
        auto& s = g_state;
        if (s.open) return;
        s = WheelState{};
        s.open = true;
        s.byGamepad = byGamepad;
        // The presses that already reached the game: their releases pass, so nothing stays held (research R7).
        for (int c = 0; c < BowInput::kMaxCode; ++c) {
            if (KeyDown(c)) s.passRelease.set(static_cast<std::size_t>(c));
        }
        UpdateGeometry(Hud::Style::Snapshot());
        Hud::State::BuildSetsSnapshot(false);
        s.lastRefreshMs = NowMs();
        RE::PlaySound("UIMenuFocus");
        BOW_DEBUG_LOG("[Wheel] open by={} sets={} active={}", byGamepad ? "gamepad" : "keyboard", s.count,
                      BowState::BowSets::Active() + 1);
    }

    void ConsumeAttackButtons() {
        auto& s = g_state;
        if (!s.open) return;
        const auto drop = [&s](int code) {
            if (code >= 0 && code < BowInput::kMaxCode) s.passRelease.reset(static_cast<std::size_t>(code));
        };
        drop(BowInput::kMouseOffset + 0);  // left mouse button
        drop(BowInput::kGamepadOffset +
             BowInput::InputUtil::GamepadIdToIndex(static_cast<int>(RE::BSWin32GamepadDevice::Key::kRightTrigger)));
        if (const auto* cm = RE::ControlMap::GetSingleton()) {
            for (const auto dev : {RE::INPUT_DEVICE::kKeyboard, RE::INPUT_DEVICE::kMouse, RE::INPUT_DEVICE::kGamepad}) {
                const auto key = cm->GetMappedKey("Right Attack/Block"sv, dev);
                if (key != RE::ControlMap::kInvalid) {
                    drop(BowInput::InputUtil::ToUnifiedIndex(dev, static_cast<int>(key)));
                }
            }
        }
        BOW_DEBUG_LOG("[Wheel] attack buttons consumed (manual draw cancelled)");
    }

    void Close(const char* reason, bool choose) {
        auto& s = g_state;
        if (!s.open) return;
        const int hovered = s.hovered;
        s = WheelState{};

        if (choose) {
            const bool changed = hovered >= 0 && ChooseSet(hovered);
            RE::PlaySound(changed ? "UIMenuOK" : "UIMenuCancel");
            BOW_DEBUG_LOG("[Wheel] close ({}) set={} changed={}", reason, hovered + 1, changed);
            return;
        }
        if (std::strcmp(reason, "esc") == 0) RE::PlaySound("UIMenuCancel");
        BOW_DEBUG_LOG("[Wheel] close ({}) nothing changes", reason);
    }

    void MarkPreview() { g_previewAtMs.store(NowMs(), std::memory_order_relaxed); }

    void OnFrame(float /*dt*/) {
        auto& s = g_state;
        if (s.open && (!RE::PlayerCharacter::GetSingleton() || BowInput::InputGate::IsInputBlockedByMenus() ||
                       BowInput::IsCaptureModeActive() || BowInput::InputGate::IsMenuFrameworkWindowOpen())) {
            Close("menu", false);
        }

        Hud::WheelSnapshot snap;
        const auto now = NowMs();
        const bool preview = !s.open && now - g_previewAtMs.load(std::memory_order_relaxed) < kPreviewWindowMs;
        if (s.open || preview) {
            const auto st = Hud::Style::Snapshot();
            UpdateGeometry(st);
            if (now - s.lastRefreshMs >= kRefreshMs) {
                Hud::State::BuildSetsSnapshot(preview);
                s.lastRefreshMs = now;
            }

            const auto& binding = BowInput::GetPopupBinding();
            snap.open = true;
            snap.preview = preview;
            if (preview) {
                // The HUD tab preview: the first set pointed at, the combo of the "Button icons" device.
                const bool gamepad = st.buttonIcons != Hud::ButtonIcons::Keyboard;
                snap.hovered = 0;
                snap.pointerX = 0.f;
                snap.pointerY = -s.limit;
                snap.hintDevice = DeviceFor(st, gamepad);
                snap.hotkeyKeys = gamepad ? binding.gp : binding.kb;
            } else {
                ClampPointer();
                UpdateHovered();
                snap.hovered = static_cast<std::int8_t>(s.hovered);
                snap.pointerX = s.pointer.x;
                snap.pointerY = s.pointer.y;
                snap.hintDevice = DeviceFor(st, s.byGamepad);
                snap.hotkeyKeys = s.byGamepad ? binding.gp : binding.kb;
            }
            FillHints(snap);
            FillTitles(snap, Hud::Snapshot::ReadSets());
        }
        Hud::Snapshot::PublishWheel(snap);
    }

    namespace detail {
        void MovePointer(float dx, float dy) {
            g_state.pointer.x += dx;
            g_state.pointer.y += dy;
            ClampPointer();
            UpdateHovered();
        }

        void SetRightStick(float x, float y) {
            const float len = std::hypot(x, y);
            if (len <= kStickDeadzone) return;  // back to the center: the last slice stays (research R7)
            g_state.pointer = {x / len * g_state.limit, -y / len * g_state.limit};
            UpdateHovered();
        }

        bool OpenedByGamepad() { return g_state.byGamepad; }

        bool TakePassRelease(int code) {
            if (code < 0 || code >= BowInput::kMaxCode) return false;
            const auto i = static_cast<std::size_t>(code);
            const bool pass = g_state.passRelease.test(i);
            g_state.passRelease.reset(i);
            return pass;
        }
    }
}
