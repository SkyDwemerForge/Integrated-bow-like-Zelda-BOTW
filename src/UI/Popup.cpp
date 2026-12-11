#include "UI/Popup.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <format>
#include <string>

#include "PCH.h"
#include "State/ChosenBow.h"
#include "State/ConsideredItem.h"
#include "UI/HudIcons.h"
#include "UI/HudLayout.h"
#include "UI/HudSnapshot.h"
#include "UI/HudStyle.h"
#include "UI/Strings.h"

namespace IntegratedBow::Popup {
    namespace {
        using BowState::ConsideredItem;
        using BowState::ConsideredKind;
        using BowState::ConsideredSource;
        using BowState::ConsiderTarget;
        using Hud::Layout::PopupElement;
        using Hud::Layout::Vec2;

        constexpr float kStickDeadzone = 0.15f;
        constexpr float kStickPxPerFrame = 12.f;
        constexpr std::int64_t kPreviewWindowMs = 250;

        struct PopupState {
            bool open{false};
            // The item read when the popup opened (data-model "PopupState").
            ConsideredItem considered;
            // What each element accepts: the considered item when its kind fits, or, in the fallback, the last bow and
            // the last arrow the player equipped (FR-002).
            ConsideredItem bowCandidate;
            ConsideredItem ammoCandidate;
            Vec2 cursor;
            float stickX{0.f};
            float stickY{0.f};
            bool menuHidden{false};
        };

        PopupState g_state;                          // NOSONAR
        std::string g_toastText;                     // NOSONAR
        std::int64_t g_toastStartMs{0};              // NOSONAR
        std::atomic<std::int64_t> g_previewAtMs{0};  // NOSONAR

        std::int64_t NowMs() {
            using Clock = std::chrono::steady_clock;
            return std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now().time_since_epoch()).count();
        }

        std::string L(std::string_view key, std::string_view fallback) { return Strings::Get(key, fallback); }

        RE::GPtr<RE::InventoryMenu> Inventory() {
            auto* ui = RE::UI::GetSingleton();
            if (!ui || !ui->IsMenuOpen(RE::InventoryMenu::MENU_NAME)) return {};
            return ui->GetMenu<RE::InventoryMenu>();
        }

        // Hides or shows the inventory's own interface while the popup is open (Integrated Magics hides its menu the
        // same way).
        bool SetMenuVisible(bool visible) {
            auto menu = Inventory();
            if (!menu || !menu->uiMovie) return false;
            RE::GFxValue v{visible};
            menu->uiMovie->SetVariable("_root.Menu_mc._visible", v);
            return true;
        }

        // Another menu opened over the inventory: the popup closes (data-model, transitions).
        bool OtherMenuOver() {
            auto* ui = RE::UI::GetSingleton();
            if (!ui) return true;
            static const RE::BSFixedString menus[] = {"Journal Menu"sv, "Console"sv,        "Loading Menu"sv,
                                                      "Main Menu"sv,    "MessageBoxMenu"sv, "Tutorial Menu"sv};
            return std::ranges::any_of(menus, [ui](const RE::BSFixedString& m) { return ui->IsMenuOpen(m); });
        }

        Hud::Layout::Placement Place(const Hud::HudStyle& st) {
            return Hud::Layout::PlacePopup(st, Hud::Screen::g_w.load(std::memory_order_relaxed),
                                           Hud::Screen::g_h.load(std::memory_order_relaxed));
        }

        PopupElement Hovered(const Hud::HudStyle& st) { return Hud::Layout::HitElement(Place(st), st, g_state.cursor); }

        void ClampCursor() {
            const float w = Hud::Screen::g_w.load(std::memory_order_relaxed);
            const float h = Hud::Screen::g_h.load(std::memory_order_relaxed);
            g_state.cursor.x = std::clamp(g_state.cursor.x, 0.f, std::max(0.f, w - 1.f));
            g_state.cursor.y = std::clamp(g_state.cursor.y, 0.f, std::max(0.f, h - 1.f));
        }

        void ReadCandidates() {
            auto& s = g_state;
            s.considered = BowState::ReadConsidered(ConsiderTarget::Any);
            s.bowCandidate = {};
            s.ammoCandidate = {};
            if (s.considered.source == ConsideredSource::LastEquipped) {
                // Fallback (US2): each element takes the last item of its own kind.
                s.bowCandidate = BowState::ReadLastEquipped(ConsiderTarget::Weapon);
                s.ammoCandidate = BowState::ReadLastEquipped(ConsiderTarget::Ammo);
                if (s.bowCandidate.kind != ConsideredKind::Weapon) s.bowCandidate = {};
                if (s.ammoCandidate.kind != ConsideredKind::Ammo) s.ammoCandidate = {};
            } else if (s.considered.kind == ConsideredKind::Weapon) {
                s.bowCandidate = s.considered;
            } else if (s.considered.kind == ConsideredKind::Ammo) {
                s.ammoCandidate = s.considered;
            }
        }

        void Open() {
            auto& s = g_state;
            ReadCandidates();
            const auto st = Hud::Style::Snapshot();
            const auto p = Place(st);
            s.cursor = p.bowCenter;
            s.stickX = s.stickY = 0.f;
            s.menuHidden = SetMenuVisible(false);
            s.open = true;
            BOW_DEBUG_LOG("[Popup] open considered={} source={}", s.considered.name,
                          BowState::ConsideredSourceName(s.considered.source));
        }

        // The name shown in the hints: the item of the element under the cursor, or the item read at open.
        std::string StatusText(PopupElement hovered, bool locked) {
            const auto& s = g_state;
            if (locked) return L("Popup_Hint_BowModeActive", "Leave bow mode to change the bow or arrow");
            if (hovered == PopupElement::Bow && s.bowCandidate.base) return s.bowCandidate.name;
            if (hovered == PopupElement::Arrow && s.ammoCandidate.base) return s.ammoCandidate.name;
            if (s.considered.source != ConsideredSource::LastEquipped && s.considered.base) return s.considered.name;
            if (s.bowCandidate.base) return s.bowCandidate.name;
            if (s.ammoCandidate.base) return s.ammoCandidate.name;
            return L("Popup_Hint_NoItem", "No item selected");
        }

        // The "Button icons" setting, whatever device is in use.
        Hud::HintDevice HintDeviceFor(const Hud::HudStyle& st) { return Hud::Icons::HintDeviceOf(st.buttonIcons); }

        void FillHints(Hud::PopupSnapshot& snap) {
            snap.hintChoose = L("Popup_Hint_Choose", "Assign");
            snap.hintClear = L("Popup_Hint_Clear", "Remove");
            snap.hintClose = L("Popup_Hint_Close", "Close");
        }

        bool ApplyBow(const ConsideredItem& item) {
            if (item.kind != ConsideredKind::Weapon || !item.base) return false;
            if (!BowState::IsInPlayerInventory(item.base, item.extra)) {
                BOW_DEBUG_LOG("[Popup] {} is not in the inventory any more", item.name);
                return false;
            }
            auto* weap = item.base->As<RE::TESObjectWEAP>();
            if (!weap || !BowState::ChooseBow(weap, item.extra)) return false;
            BowState::RefreshInventoryListIfOpen();
            return true;
        }

        bool ApplyAmmo(const ConsideredItem& item) {
            if (item.kind != ConsideredKind::Ammo || !item.base) return false;
            if (!BowState::IsInPlayerInventory(item.base, nullptr)) {
                BOW_DEBUG_LOG("[Popup] {} is not in the inventory any more", item.name);
                return false;
            }
            return BowState::SetPreferredArrow(item.base->As<RE::TESAmmo>());
        }
    }

    bool IsOpen() { return g_state.open; }

    void OnPopupHotkey() {
        if (g_state.open) {
            Close("hotkey");
            return;
        }
        if (!Inventory()) return;
        Open();
    }

    void Close(const char* reason) {
        auto& s = g_state;
        if (!s.open) return;
        if (s.menuHidden) SetMenuVisible(true);
        s = PopupState{};
        BOW_DEBUG_LOG("[Popup] close ({})", reason);
        (void)reason;
    }

    void OnQuickChoose() {
        if (!BowState::CanChangeChoice()) {
            BOW_DEBUG_LOG("[QuickChoose] -> locked (bow mode)");
            return;
        }
        const auto item = BowState::ReadConsidered(ConsiderTarget::Any);
        std::string text;
        if (item.kind == ConsideredKind::Weapon && ApplyBow(item)) {
            text = L("QuickChoose_Bow", "Bow chosen: {}");
        } else if (item.kind == ConsideredKind::Ammo && ApplyAmmo(item)) {
            text = L("QuickChoose_Arrow", "Preferred arrow: {}");
        } else {
            BOW_DEBUG_LOG("[QuickChoose] {} -> ignored", item.name);
            return;
        }
        BOW_DEBUG_LOG("[QuickChoose] {} -> {}", item.name, item.kind == ConsideredKind::Weapon ? "bow" : "arrow");

        if (const auto pos = text.find("{}"); pos != std::string::npos) {
            text.replace(pos, 2, item.name);
        } else {
            text += ' ';
            text += item.name;
        }
        g_toastText = std::move(text);
        g_toastStartMs = NowMs();
        RE::PlaySound("UIMenuOK");
    }

    void MarkPreview() { g_previewAtMs.store(NowMs(), std::memory_order_relaxed); }

    void OnFrame(float /*dt*/) {
        auto& s = g_state;
        if (s.open) {
            if (!Inventory()) {
                Close("inventory closed");
            } else if (OtherMenuOver()) {
                Close("menu over the inventory");
            }
        }

        Hud::PopupSnapshot snap;
        snap.toastText = g_toastText;
        snap.toastStartMs = g_toastStartMs;

        const auto st = Hud::Style::Snapshot();
        if (s.open) {
            // The left stick moves the cursor every frame it is held (Integrated Magics' FilterMouseForPopup).
            if (std::abs(s.stickX) > kStickDeadzone || std::abs(s.stickY) > kStickDeadzone) {
                s.cursor.x += s.stickX * kStickPxPerFrame;
                s.cursor.y -= s.stickY * kStickPxPerFrame;
                ClampCursor();
            }

            const auto hovered = Hovered(st);
            const bool locked = !BowState::CanChangeChoice();
            snap.open = true;
            snap.cursorX = s.cursor.x;
            snap.cursorY = s.cursor.y;
            snap.hovered = static_cast<std::uint8_t>(hovered);
            snap.locked = locked;
            snap.acceptsBow = !locked && s.bowCandidate.kind == ConsideredKind::Weapon;
            snap.acceptsArrow = !locked && s.ammoCandidate.kind == ConsideredKind::Ammo;
            snap.hintDevice = HintDeviceFor(st);
            snap.status = StatusText(hovered, locked);
            FillHints(snap);
        } else if (NowMs() - g_previewAtMs.load(std::memory_order_relaxed) < kPreviewWindowMs) {
            // The HUD tab preview (contract popup-style-ini.md): the popup at its place, nothing to choose.
            const auto p = Place(st);
            snap.open = true;
            snap.preview = true;
            snap.cursorX = p.bowCenter.x;
            snap.cursorY = p.bowCenter.y;
            snap.hovered = static_cast<std::uint8_t>(PopupElement::Bow);
            snap.acceptsBow = true;
            snap.hintDevice = HintDeviceFor(st);
            snap.status = "-";
            FillHints(snap);
        }
        Hud::Snapshot::PublishPopup(snap);
    }

    namespace detail {
        void MoveCursor(float dx, float dy) {
            g_state.cursor.x += dx;
            g_state.cursor.y += dy;
            ClampCursor();
        }

        void SetLeftStick(float x, float y) {
            g_state.stickX = x;
            g_state.stickY = y;
        }

        bool Choose() {
            auto& s = g_state;
            if (!s.open) return true;
            const auto st = Hud::Style::Snapshot();
            const auto p = Place(st);
            const auto hovered = Hud::Layout::HitElement(p, st, s.cursor);
            if (hovered == PopupElement::None) {
                if (!Hud::Layout::Contains(Hud::Layout::PopupHintsRect(p, p.pxScale), s.cursor)) {
                    Close("click outside");
                    return false;
                }
                return true;
            }
            if (!BowState::CanChangeChoice()) {
                BOW_DEBUG_LOG("[Popup] choose {} -> locked", hovered == PopupElement::Bow ? "bow" : "arrow");
                return true;
            }
            const bool changed = hovered == PopupElement::Bow ? ApplyBow(s.bowCandidate) : ApplyAmmo(s.ammoCandidate);
            BOW_DEBUG_LOG("[Popup] choose {} -> {}", hovered == PopupElement::Bow ? "bow" : "arrow",
                          changed ? "changed" : "no change");
            (void)changed;
            return true;
        }

        void Clear() {
            auto& s = g_state;
            if (!s.open) return;
            const auto st = Hud::Style::Snapshot();
            const auto hovered = Hovered(st);
            if (hovered == PopupElement::None) return;
            if (!BowState::CanChangeChoice()) {
                BOW_DEBUG_LOG("[Popup] clear {} -> locked", hovered == PopupElement::Bow ? "bow" : "arrow");
                return;
            }
            bool changed = false;
            if (hovered == PopupElement::Bow) {
                changed = BowState::ClearChosenBow();
                // FR-029: the mark leaves the bow at once too.
                if (changed) BowState::RefreshInventoryListIfOpen();
            } else {
                changed = BowState::SetPreferredArrow(nullptr);
            }
            BOW_DEBUG_LOG("[Popup] clear {} -> {}", hovered == PopupElement::Bow ? "bow" : "arrow",
                          changed ? "changed" : "no change");
            (void)changed;
        }
    }
}
