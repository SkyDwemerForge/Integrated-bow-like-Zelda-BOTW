#include "Input/HotkeyCombo.h"
#include "Input/HotkeyRuntime.h"
#include "Input/InputGate.h"
#include "Input/InputState.h"
#include "PCH.h"
#include "UI/Wheel.h"

// Spec 007 (research R7, contract wheel-input.md §3): the input of the open wheel. The mouse and the right stick point
// the wheel; the left stick and every key the wheel does not use reach the game (the player walks); the hotkeys, the
// mouse buttons, the triggers and the attack and block events are taken, except the release of a key whose press
// reached the game before the wheel opened.
namespace IntegratedBow::Wheel {
    namespace {
        using BowInput::kGamepadOffset;
        using BowInput::kMouseOffset;

        constexpr int kEsc = 0x01;

        int PadCode(RE::BSWin32GamepadDevice::Key key) {
            return kGamepadOffset + BowInput::InputUtil::GamepadIdToIndex(static_cast<int>(key));
        }

        const int kPadClose = PadCode(RE::BSWin32GamepadDevice::Key::kY);
        const int kPadLT = PadCode(RE::BSWin32GamepadDevice::Key::kLeftTrigger);
        const int kPadRT = PadCode(RE::BSWin32GamepadDevice::Key::kRightTrigger);

        bool KeyDown(int code) {
            if (code < 0 || code >= BowInput::kMaxCode) return false;
            return BowInput::Inputs().down[static_cast<std::size_t>(code)].load(std::memory_order_relaxed);
        }

        bool IsHotkeyCode(int code) {
            return BowInput::BindingContains(BowInput::GetPopupBinding(), code) ||
                   BowInput::BindingContains(BowInput::GetActivationBinding(), code);
        }

        bool IsAttackButton(RE::INPUT_DEVICE dev, int code, std::string_view ue) {
            return dev == RE::INPUT_DEVICE::kMouse || code == kPadLT || code == kPadRT ||
                   BowInput::InputGate::IsAttackEvent(ue);
        }

        // A key of the combo that opened the wheel is no longer down: the wheel closes and chooses (contract §4).
        bool OpeningComboReleased() {
            const auto& b = BowInput::GetPopupBinding();
            const auto& combo = detail::OpenedByGamepad() ? b.gp : b.kb;
            return !BowInput::ComboDown(combo, KeyDown);
        }
    }

    void FilterEvents(RE::InputEvent** evns) {
        if (!evns || !IsOpen()) return;

        RE::InputEvent* prev = nullptr;
        RE::InputEvent* cur = *evns;
        bool open = true;
        while (cur && open) {
            RE::InputEvent* next = cur->next;
            bool remove = false;

            switch (cur->GetEventType()) {
                case RE::INPUT_EVENT_TYPE::kMouseMove: {
                    const auto* mm = static_cast<const RE::MouseMoveEvent*>(cur);
                    detail::MovePointer(static_cast<float>(mm->mouseInputX), static_cast<float>(mm->mouseInputY));
                    remove = true;
                    break;
                }
                case RE::INPUT_EVENT_TYPE::kThumbstick: {
                    const auto* ts = static_cast<const RE::ThumbstickEvent*>(cur);
                    if (ts->IsRight()) {
                        detail::SetRightStick(ts->xValue, ts->yValue);
                        remove = true;
                    }
                    break;
                }
                case RE::INPUT_EVENT_TYPE::kButton: {
                    const auto* btn = cur->AsButtonEvent();
                    const auto dev = btn->GetDevice();
                    const int code = BowInput::InputUtil::ToUnifiedIndex(dev, static_cast<int>(btn->GetIDCode()));
                    const bool isRelease = btn->Value() <= 0.f;
                    const bool isFresh = !isRelease && btn->HeldDuration() <= 0.f;
                    const std::string_view ue = btn->QUserEvent();

                    if (code == kEsc || code == kPadClose) {
                        remove = !(isRelease && detail::TakePassRelease(code));
                        if (isFresh) {
                            Close("esc", false);
                            open = false;
                        }
                    } else if (IsHotkeyCode(code) || IsAttackButton(dev, code, ue)) {
                        // After ConsumeAttackButtons the attack buttons are no longer in passRelease (FR-025).
                        remove = !(isRelease && detail::TakePassRelease(code));
                    } else if (isRelease) {
                        (void)detail::TakePassRelease(code);
                    }
                    break;
                }
                default:
                    break;  // kChar and the rest pass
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

        if (IsOpen() && OpeningComboReleased()) Close("release", true);
    }
}
