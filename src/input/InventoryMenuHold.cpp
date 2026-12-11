#include "Input/InventoryMenuHold.h"

#include <algorithm>
#include <utility>
#include <vector>

#include "Input/HotkeyCombo.h"
#include "Input/HotkeyRuntime.h"
#include "PCH.h"

namespace BowInput {
    namespace {
        constexpr std::uint32_t kMouseWheelUp = 8;
        constexpr std::uint32_t kMouseWheelDown = 9;

        bool KeyDown(int code) {
            if (code < 0 || code >= kMaxCode) return false;
            return Inputs().down[static_cast<std::size_t>(code)].load(std::memory_order_relaxed);
        }

        // The four combos of the hold: activation and popup, keyboard and gamepad. The visitor returns true to stop.
        template <class Fn>
        void ForEachHoldCombo(Fn&& fn) {
            const HotkeyBinding* bindings[2] = {&GetActivationBinding(), &GetPopupBinding()};
            for (const auto* b : bindings) {
                if (fn(b->kb)) return;
                if (fn(b->gp)) return;
            }
        }

        bool IsHoldCode(int code) {
            bool found = false;
            ForEachHoldCombo([&](const Combo& c) {
                found = ComboContains(c, code);
                return found;
            });
            return found;
        }

        bool FullyHeldComboWith(int code) {
            bool found = false;
            ForEachHoldCombo([&](const Combo& c) {
                found = ComboContains(c, code) && ComboDown(c, KeyDown);
                return found;
            });
            return found;
        }

        MenuFate& FateOf(InventoryMenuHoldState& h, int code) {
            static MenuFate s_dummy{MenuFate::None};  // NOSONAR
            if (code < 0 || code >= kMaxCode) return s_dummy = MenuFate::None;
            return h.fate[static_cast<std::size_t>(code)];
        }

        void RefreshFate(InventoryMenuHoldState& h, int code, MenuFate fallback) {
            const auto same = [code](const HeldEvent& e) { return e.unifiedCode == code; };
            auto& fate = FateOf(h, code);
            if (std::ranges::any_of(h.queue, same))
                fate = MenuFate::Held;
            else if (std::ranges::any_of(h.outbox, same))
                fate = MenuFate::Handing;
            else
                fate = fallback;
        }

        // A fully held combo takes every queued or outbox event of its codes. The outbox holds the older events, so
        // it goes first and the last erased event of each code decides its fate.
        void ConsumeForCombo(const Combo& combo, InventoryMenuHoldState& h) {
            std::vector<std::pair<int, bool>> erased;  // code, last erased event was a release
            const auto take = [&](const HeldEvent& e) {
                if (!ComboContains(combo, e.unifiedCode)) return false;
                BOW_DEBUG_LOG("[MenuHold] {} {}consumed", e.unifiedCode, e.isPress ? "" : "release ");
                const auto it = std::ranges::find(erased, e.unifiedCode, &std::pair<int, bool>::first);
                if (it == erased.end())
                    erased.emplace_back(e.unifiedCode, !e.isPress);
                else
                    it->second = !e.isPress;
                return true;
            };
            std::erase_if(h.outbox, take);
            std::erase_if(h.queue, take);
            for (const auto& [code, lastRelease] : erased)
                FateOf(h, code) = lastRelease ? MenuFate::None : MenuFate::Consumed;
        }

        // §2 for one button event. Returns true to keep it from the menu.
        bool Classify(const RE::ButtonEvent* btn, InventoryMenuHoldState& h) {
            const auto dev = btn->GetDevice();
            const auto raw = btn->GetIDCode();
            // The mouse wheel always passes.
            if (dev == RE::INPUT_DEVICE::kMouse && (raw == kMouseWheelUp || raw == kMouseWheelDown)) return false;
            const int code = InputUtil::ToUnifiedIndex(dev, static_cast<int>(raw));
            if (code < 0 || code >= kMaxCode) return false;

            const float value = btn->Value();
            const float heldSecs = btn->HeldDuration();
            const bool isRelease = value <= 0.f;
            const bool isFresh = !isRelease && heldSecs <= 0.f;
            const HeldEvent entry{dev, raw, btn->QUserEvent(), value, heldSecs, code, isFresh, 0.f};
            auto& fate = FateOf(h, code);

            if (isFresh) {
                if (!IsHoldCode(code)) return false;
                if (FullyHeldComboWith(code)) {
                    fate = MenuFate::Consumed;
                    BOW_DEBUG_LOG("[MenuHold] {} consumed", code);
                    return true;
                }
                h.queue.push_back(entry);
                fate = MenuFate::Held;
                BOW_DEBUG_LOG("[MenuHold] {} held (queue={})", code, h.queue.size());
                return true;
            }

            // Held repeats and releases follow their press. A repeat is never stored.
            switch (fate) {
                case MenuFate::Held:
                    if (isRelease) h.queue.push_back(entry);
                    return true;
                case MenuFate::Handing:
                    if (isRelease) h.outbox.push_back(entry);
                    return true;
                case MenuFate::Consumed:
                    if (isRelease) {
                        fate = MenuFate::None;
                        BOW_DEBUG_LOG("[MenuHold] {} release consumed", code);
                    }
                    return true;
                default:
                    if (isRelease) fate = MenuFate::None;
                    return false;
            }
        }
    }

    InventoryMenuHoldState& GetInventoryHold() noexcept {
        static InventoryMenuHoldState s;  // NOSONAR
        return s;
    }

    void FilterInventoryEvents(RE::InputEvent** evns, InventoryMenuHoldState& hold) {
        if (!evns) return;
        RE::InputEvent* prev = nullptr;
        RE::InputEvent* cur = *evns;
        while (cur) {
            RE::InputEvent* next = cur->next;
            bool remove = false;
            if (const auto* btn = cur->AsButtonEvent()) remove = Classify(btn, hold);

            if (remove) {
                if (prev)
                    prev->next = next;
                else
                    *evns = next;
            } else {
                prev = cur;
            }
            cur = next;
        }
    }

    void TickInventoryHold(float dt, InventoryMenuHoldState& hold) {
        // 1. A completed hotkey takes its keys, wherever they wait.
        if (!hold.queue.empty() || !hold.outbox.empty()) {
            ForEachHoldCombo([&](const Combo& c) {
                if (ComboDown(c, KeyDown)) ConsumeForCombo(c, hold);
                return false;
            });
        }

        // 2. Age the queued presses.
        const float step = dt > 0.f ? dt : 0.f;
        for (auto& e : hold.queue)
            if (e.isPress) e.ageSecs += step;

        // 3. Hand over in arrival order: a press when its window ended or its key is released, a release at once.
        while (!hold.queue.empty()) {
            const HeldEvent front = hold.queue.front();
            if (front.isPress) {
                const bool windowEnded = front.ageSecs >= kInventoryHoldSec;
                if (!windowEnded && KeyDown(front.unifiedCode)) break;
                BOW_DEBUG_LOG("[MenuHold] {} handed after {:.2f}s ({})", front.unifiedCode, front.ageSecs,
                              windowEnded ? "window" : "released");
            }
            hold.queue.pop_front();
            hold.outbox.push_back(front);
            RefreshFate(hold, front.unifiedCode, MenuFate::Handing);
        }
    }

    std::optional<HeldEvent> PopInventoryOutbox(InventoryMenuHoldState& hold) {
        if (hold.outbox.empty()) return std::nullopt;
        HeldEvent sent = hold.outbox.front();
        hold.outbox.pop_front();
        RefreshFate(hold, sent.unifiedCode, sent.isPress ? MenuFate::Passed : MenuFate::None);
        return sent;
    }

    void MarkConsumed(InventoryMenuHoldState& hold, int unifiedCode) {
        if (unifiedCode < 0 || unifiedCode >= kMaxCode) return;
        hold.fate[static_cast<std::size_t>(unifiedCode)] = MenuFate::Consumed;
    }

    void ClearInventoryHold(InventoryMenuHoldState& hold, [[maybe_unused]] const char* reason) {
        const auto n = hold.queue.size() + hold.outbox.size();
        if (n > 0) BOW_DEBUG_LOG("[MenuHold] {} queued event(s) dropped ({})", n, reason);
        hold.queue.clear();
        hold.outbox.clear();
        hold.fate.fill(MenuFate::None);
    }
}
