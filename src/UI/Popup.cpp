#include "UI/Popup.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <format>
#include <string>

#include "PCH.h"
#include "State/BowSets.h"
#include "State/ChosenBow.h"
#include "State/ConsideredItem.h"
#include "UI/HudIcons.h"
#include "UI/HudLayout.h"
#include "UI/HudSnapshot.h"
#include "UI/HudState.h"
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
        // Spec 007 (research R9): the sets' availability and counts are read on open and every 250 ms.
        constexpr std::int64_t kSetsRefreshMs = 250;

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
        std::int64_t g_setsRefreshMs{0};             // NOSONAR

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

        // Spec 007 (research R8): the N sets on a ring; with one set, the popup of spec 006.
        Hud::Layout::RingPlacement Place(const Hud::HudStyle& st) {
            return Hud::Layout::PlaceRing(st, st.popup.scale, st.popup.offsetX, st.popup.offsetY,
                                          BowState::BowSets::VisibleCount(),
                                          Hud::Screen::g_w.load(std::memory_order_relaxed),
                                          Hud::Screen::g_h.load(std::memory_order_relaxed));
        }

        Hud::Layout::RingHit Hovered(const Hud::HudStyle& st) {
            return Hud::Layout::HitRing(Place(st), st, g_state.cursor);
        }

        // The set the cursor opens on: the active one.
        Vec2 ActiveBowCenter(const Hud::Layout::RingPlacement& ring) {
            const auto active = std::min<int>(BowState::BowSets::Active(), ring.count - 1);
            return ring.pairs[static_cast<std::size_t>(std::max(active, 0))].bowCenter;
        }

        void RefreshSets(bool preview, bool force) {
            const auto now = NowMs();
            if (!force && now - g_setsRefreshMs < kSetsRefreshMs) return;
            Hud::State::BuildSetsSnapshot(preview);
            g_setsRefreshMs = now;
        }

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
            s.cursor = ActiveBowCenter(Place(st));
            s.stickX = s.stickY = 0.f;
            RefreshSets(false, true);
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

        // Spec 007: the item goes into set `set`; on the active set the mirror (chosen bow, preferred arrow) follows.
        bool ApplyBow(std::size_t set, const ConsideredItem& item) {
            if (item.kind != ConsideredKind::Weapon || !item.base) return false;
            if (!BowState::IsInPlayerInventory(item.base, item.extra)) {
                BOW_DEBUG_LOG("[Popup] {} is not in the inventory any more", item.name);
                return false;
            }
            auto* weap = item.base->As<RE::TESObjectWEAP>();
            if (!weap || !BowState::BowSets::SetBow(set, weap, item.extra)) return false;
            // FR-029: the chosen bow's mark moves at once.
            if (set == BowState::BowSets::Active()) BowState::RefreshInventoryListIfOpen();
            return true;
        }

        bool ApplyAmmo(std::size_t set, const ConsideredItem& item) {
            if (item.kind != ConsideredKind::Ammo || !item.base) return false;
            if (!BowState::IsInPlayerInventory(item.base, nullptr)) {
                BOW_DEBUG_LOG("[Popup] {} is not in the inventory any more", item.name);
                return false;
            }
            return BowState::BowSets::SetArrow(set, item.base->As<RE::TESAmmo>());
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
        // Spec 007 (FR-011): the Quick Choose acts on the active set.
        const std::size_t set = BowState::BowSets::Active();
        std::string text;
        if (item.kind == ConsideredKind::Weapon && ApplyBow(set, item)) {
            text = L("QuickChoose_Bow", "Bow chosen: {}");
        } else if (item.kind == ConsideredKind::Ammo && ApplyAmmo(set, item)) {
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

            RefreshSets(false, false);
            const auto hovered = Hovered(st);
            const bool locked = !BowState::CanChangeChoice();
            snap.open = true;
            snap.cursorX = s.cursor.x;
            snap.cursorY = s.cursor.y;
            snap.hoveredSet = static_cast<std::int8_t>(hovered.set);
            snap.hoveredElement = static_cast<std::uint8_t>(hovered.element);
            snap.locked = locked;
            snap.acceptsBow = !locked && s.bowCandidate.kind == ConsideredKind::Weapon;
            snap.acceptsArrow = !locked && s.ammoCandidate.kind == ConsideredKind::Ammo;
            snap.hintDevice = HintDeviceFor(st);
            snap.status = StatusText(hovered.element, locked);
            FillHints(snap);
        } else if (NowMs() - g_previewAtMs.load(std::memory_order_relaxed) < kPreviewWindowMs) {
            // The HUD tab preview (contract popup-style-ini.md): the popup at its place, nothing to choose.
            RefreshSets(true, false);
            const auto ring = Place(st);
            const auto bow = ring.pairs[0].bowCenter;
            snap.open = true;
            snap.preview = true;
            snap.cursorX = bow.x;
            snap.cursorY = bow.y;
            snap.hoveredSet = 0;
            snap.hoveredElement = static_cast<std::uint8_t>(PopupElement::Bow);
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
            const auto ring = Place(st);
            const auto hit = Hud::Layout::HitRing(ring, st, s.cursor);
            if (hit.element == PopupElement::None) {
                if (!Hud::Layout::Contains(Hud::Layout::RingHintsRect(ring), s.cursor)) {
                    Close("click outside");
                    return false;
                }
                return true;
            }
            const char* what = hit.element == PopupElement::Bow ? "bow" : "arrow";
            if (!BowState::CanChangeChoice()) {
                BOW_DEBUG_LOG("[Popup] choose set {} {} -> locked", hit.set + 1, what);
                return true;
            }
            const auto set = static_cast<std::size_t>(hit.set);
            const bool changed = hit.element == PopupElement::Bow ? ApplyBow(set, s.bowCandidate)
                                                                  : ApplyAmmo(set, s.ammoCandidate);
            if (changed) RefreshSets(false, true);
            BOW_DEBUG_LOG("[Popup] choose set {} {} -> {}", hit.set + 1, what, changed ? "changed" : "no change");
            (void)what;
            return true;
        }

        void Clear() {
            auto& s = g_state;
            if (!s.open) return;
            const auto st = Hud::Style::Snapshot();
            const auto hit = Hovered(st);
            if (hit.element == PopupElement::None) return;
            const char* what = hit.element == PopupElement::Bow ? "bow" : "arrow";
            if (!BowState::CanChangeChoice()) {
                BOW_DEBUG_LOG("[Popup] clear set {} {} -> locked", hit.set + 1, what);
                return;
            }
            const auto set = static_cast<std::size_t>(hit.set);
            bool changed = false;
            if (hit.element == PopupElement::Bow) {
                changed = BowState::BowSets::ClearBow(set);
                // FR-029: the mark leaves the bow at once too.
                if (changed && set == BowState::BowSets::Active()) BowState::RefreshInventoryListIfOpen();
            } else {
                changed = BowState::BowSets::ClearArrow(set);
            }
            if (changed) RefreshSets(false, true);
            BOW_DEBUG_LOG("[Popup] clear set {} {} -> {}", hit.set + 1, what, changed ? "changed" : "no change");
            (void)what;
            (void)changed;
        }
    }
}
