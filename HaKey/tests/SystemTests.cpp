#include <span>
#include <stdexcept>
#include <vector>

#if LINUX
#include <cerrno>
#include <linux/input.h>
#include <system_error>
#endif

import Core;
import KeyCode;
import KeyState;
import System;

using namespace HaKey;

void Require(bool condition, const char* message)
{
    if (!condition)
        throw std::logic_error(message);
}

#if LINUX
void LinuxLockLedCapabilities()
{
    constexpr auto caps = 1UL << LED_CAPSL;
    constexpr auto num = 1UL << LED_NUML;
    for (auto supported : {0UL, caps, num, caps | num})
    {
        Core::KeyToggleState toggles{true, false};
        const bool ok = System::ReadLinuxLockLeds(toggles, [&](unsigned long request, unsigned long* mask) {
            if (request == EVIOCGBIT(EV_LED, sizeof(*mask)))
                *mask = supported;
            else
            {
                Require(supported && request == EVIOCGLED(sizeof(*mask)), "Unexpected LED request");
                *mask = num;
            }
            return sizeof(*mask);
        });
        Require(ok && toggles.caps_lock == !(supported & caps) && toggles.num_lock == bool(supported & num),
                "Unsupported LED changed the predicted toggle state");
    }
}

void LinuxLockLedReadFailure()
{
    for (int fail_at : {1, 2})
    {
        Core::KeyToggleState toggles{true, true};
        int calls = 0;
        const bool ok = System::ReadLinuxLockLeds(toggles, [&](unsigned long, unsigned long* mask) {
            if (++calls == fail_at)
            {
                errno = EIO;
                return -1;
            }
            *mask = 1UL << LED_CAPSL;
            return int(sizeof(*mask));
        });
        Require(!ok && toggles.caps_lock && toggles.num_lock, "Failed query lost predicted toggles");
    }
}
#endif
