#include <initializer_list>
#include <memory>
#include <stdexcept>

#include <windows.h>

import Core;
import KeyCode;
import KeyDispatcher;
import KeyState;
import System;

using namespace HaKey;

static void Require(bool condition, const char* message)
{
    if (!condition)
        throw std::logic_error(message);
}

void ExtendedWindowsKeys()
{
    for (auto vk : {VK_RETURN, VK_LEFT})
    {
        const WORD scan = vk == VK_RETURN ? 0x1c : 0x4b;
        auto physical = [&](bool extended, KeyState state) {
            return System::DecodeWindowsKey(vk, scan, extended ? LLKHF_EXTENDED : 0, state);
        };

        const auto standard_key = physical(false, Down);
        const auto extended_key = physical(true, Down);
        Require(standard_key.code != extended_key.code, "Both physical keys have the same identity");
        KeyDispatcher dispatcher;
        auto expect = [&](Core::Key key, bool extended, KeyState state) {
            const auto& events = dispatcher.Process(key);
            Require(events.size() == 1 && events[0].state == state,
                    "Pass-through lost or repeated a physical key");
            const auto output = System::EncodeWindowsKey(events[0]);
            const DWORD flags = KEYEVENTF_SCANCODE | (extended ? KEYEVENTF_EXTENDEDKEY : 0)
                | (state == Up ? KEYEVENTF_KEYUP : 0);
            Require(output.wScan == scan && output.dwFlags == flags, "Lost physical scan code or flags");
        };
        expect(standard_key, false, Down);
        expect(extended_key, true, Down);
        expect(extended_key, true, Repeat);
        expect(physical(false, Up), false, Up);
        expect(physical(true, Up), true, Up);
    }
}

void WindowsMappedExtendedKeys()
{
    for (auto code : {LEFT, RIGHTCTRL, RIGHTALT, KP_ENTER})
    {
        const auto key = System::EncodeWindowsKey({code, Up});
        const auto vk = code == KP_ENTER ? VK_RETURN : static_cast<WORD>(code);
        Require(key.wVk == vk && key.dwFlags == (KEYEVENTF_KEYUP | KEYEVENTF_EXTENDEDKEY),
                "A generated extended key lost its identity");
    }
    Require(System::EncodeWindowsKey({LEFTCTRL, Down}).dwFlags == 0, "Left Ctrl was marked extended");
}

void WindowsExtendedCleanup()
{
    const Core::Key down[] = {
        System::DecodeWindowsKey(VK_RETURN, 0x1c, 0, Down),
        System::DecodeWindowsKey(VK_RETURN, 0x1c, LLKHF_EXTENDED, Down)
    };
    System::InjectedKeys output;
    output.Send(down, [](auto batch) { return batch.size(); });
    Require(output.ForwardPhysical(System::DecodeWindowsKey(VK_RETURN, 0x1c, 0, Up), [] { return 0; }) == 0,
            "Expected to forward main Enter release");

    int released = 0;
    Require(output.ReleaseAll([&](auto batch) {
        const auto input = System::EncodeWindowsKey(batch.front());
        Require(input.wScan == 0x1c && input.dwFlags == (KEYEVENTF_SCANCODE | KEYEVENTF_EXTENDEDKEY | KEYEVENTF_KEYUP),
                "Cleanup did not release keypad Enter using its scan code");
        ++released;
        return 1;
    }), "Cleanup failed");
    Require(released == 1, "Expected only keypad Enter to need cleanup");
}
