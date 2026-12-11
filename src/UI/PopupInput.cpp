#include <cmath>

#include "Input/HotkeyCombo.h"
#include "Input/HotkeyRuntime.h"
#include "Input/InputState.h"
#include "Input/InventoryMenuHold.h"
#include "PCH.h"
#include "UI/Popup.h"

// Spec 006 (research R5, contract popup-input.md §1): the input of the open popup. Every mouse move, stick and button
// event is taken from the list and turned into a popup action; only the release of a key the popup does not use, and
// Tab (closes the inventory, FR-012), reach the menu.
namespace IntegratedBow::Popup {
    namespace {
        using BowInput::kGamepadOffset;
        using BowInput::kMouseOffset;

        constexpr int kEsc = 0x01;
        constexpr int kTab = 0x0F;
        constexpr int kMouseLeft = kMouseOffset + 0;
        constexpr int kMouseRight = kMouseOffset + 1;

        int PadCode(RE::BSWin32GamepadDevice::Key key) {
            return kGamepadOffset + BowInput::InputUtil::GamepadIdToIndex(static_cast<int>(key));
        }

        // The controller buttons follow the spec's clarification, written with PlayStation names: Cross chooses,
        // Circle clears, Triangle closes (A, B and Y on Xbox; FR-012, FR-014). Integrated Magics chooses with Xbox X
        // instead (research R5): change kPadChoose to switch.
        const int kPadChoose = PadCode(RE::BSWin32GamepadDevice::Key::kA);
        const int kPadClear = PadCode(RE::BSWin32GamepadDevice::Key::kB);
        const int kPadClose = PadCode(RE::BSWin32GamepadDevice::Key::kY);

        bool KeyDown(int code) {
            if (code < 0 || code >= BowInput::kMaxCode) return false;
            return BowInput::Inputs().down[static_cast<std::size_t>(code)].load(std::memory_order_relaxed);
        }

        bool IsPopupKey(int code) {
            return code == kEsc || code == kMouseLeft || code == kMouseRight || code == kPadChoose ||
                   code == kPadClear || code == kPadClose ||
                   BowInput::BindingContains(BowInput::GetPopupBinding(), code);
        }

        // The popup's combo completed with this press: the popup closes and the combo's keys never reach the menu.
        bool PopupComboCompleted(int code) {
            const auto& b = BowInput::GetPopupBinding();
            if (!BowInput::BindingContains(b, code)) return false;
            return BowInput::ComboDown(b.kb, KeyDown) || BowInput::ComboDown(b.gp, KeyDown);
        }

        void ConsumeDownPopupKeys() {
            const auto& b = BowInput::GetPopupBinding();
            auto& hold = BowInput::GetInventoryHold();
            for (const auto* combo : {&b.kb, &b.gp}) {
                for (const int c : *combo)
                    if (KeyDown(c)) BowInput::MarkConsumed(hold, c);
            }
        }

        // One fresh press. Returns false when the popup closed.
        bool OnPress(int code) {
            auto& hold = BowInput::GetInventoryHold();
            if (PopupComboCompleted(code)) {
                Close("hotkey");
                ConsumeDownPopupKeys();
                return false;
            }
            if (code == kEsc || code == kPadClose) {
                Close("esc");
                BowInput::MarkConsumed(hold, code);
                return false;
            }
            if (code == kMouseLeft || code == kPadChoose) {
                if (!detail::Choose()) {
                    BowInput::MarkConsumed(hold, code);
                    return false;
                }
                return true;
            }
            if (code == kMouseRight || code == kPadClear) detail::Clear();
            return true;
        }
    }

    void FilterEvents(RE::InputEvent** evns) {
        if (!evns || !IsOpen()) return;

        RE::InputEvent* prev = nullptr;
        RE::InputEvent* cur = *evns;
        bool open = true;
        while (cur && open) {
            RE::InputEvent* next = cur->next;
            bool remove = true;

            switch (cur->GetEventType()) {
                case RE::INPUT_EVENT_TYPE::kMouseMove: {
                    const auto* mm = static_cast<const RE::MouseMoveEvent*>(cur);
                    detail::MoveCursor(static_cast<float>(mm->mouseInputX), static_cast<float>(mm->mouseInputY));
                    break;
                }
                case RE::INPUT_EVENT_TYPE::kThumbstick: {
                    const auto* ts = static_cast<const RE::ThumbstickEvent*>(cur);
                    if (ts->IsLeft()) {
                        detail::SetLeftStick(ts->xValue, ts->yValue);
                    }
                    break;
                }
                case RE::INPUT_EVENT_TYPE::kButton: {
                    const auto* btn = cur->AsButtonEvent();
                    const auto dev = btn->GetDevice();
                    const int code = BowInput::InputUtil::ToUnifiedIndex(dev, static_cast<int>(btn->GetIDCode()));
                    const bool isRelease = btn->Value() <= 0.f;
                    const bool isFresh = !isRelease && btn->HeldDuration() <= 0.f;

                    if (code == kTab) {
                        remove = false;  // closes the inventory, and the popup with it
                    } else if (isRelease) {
                        remove = IsPopupKey(code);
                    } else if (isFresh && code >= 0) {
                        open = OnPress(code);
                    }
                    break;
                }
                case RE::INPUT_EVENT_TYPE::kChar:
                    break;
                default:
                    remove = false;
                    break;
            }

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
}
