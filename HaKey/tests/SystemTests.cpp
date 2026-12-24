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

void PartialInjection()
{
    System::InjectedKeys output;
    const Core::Key keys[] = {{LEFTCTRL, Down}, {J, Down}, {J, Up}, {LEFTCTRL, Up}};
    std::size_t offset = 0;
    output.Send(keys, [&](auto remaining) {
        Require(remaining.data() == keys + offset && remaining.size() == 4 - offset,
                "Expected only the unaccepted suffix");
        offset += 2;
        return 2;
    });
    Require(offset == 4, "Incomplete delivery");
    Require(output.ReleaseAll([](auto) { return 0; }), "Attempted to release a key twice");
}

void ExcessInjectionCount()
{
    System::InjectedKeys output;
    const Core::Key keys[] = {{J, Down}};
    try
    {
        output.Send(keys, [](auto batch) { return batch.size() + 1; });
    }
    catch (const std::runtime_error&)
    {
        Require(output.ReleaseAll([](auto) { return 0; }), "Invalid count recorded a held key");
        return;
    }
    throw std::logic_error("Accepted more events than submitted");
}

void FailedInjection()
{
    System::InjectedKeys output;
    const Core::Key initial[] = {{LEFTCTRL, Down}};
    output.Send(initial, [](auto batch) { return batch.size(); });
    const Core::Key keys[] = {{J, Down}, {J, Repeat}, {J, Up}, {X, Down}};
    int calls = 0;
    bool failed = false;
    try
    {
        output.Send(keys, [&](auto) {
            Require(++calls <= 2, "Retried injection without progress");
            return calls == 1 ? 2 : 0;
        });
    }
    catch (const std::runtime_error&)
    {
        failed = true;
    }
    Require(failed && calls == 2, "Injection failure was not reported");

    std::vector<KeyCode> attempted;
    const bool released = output.ReleaseAll([&](auto batch) {
        Require(batch.size() == 1 && batch.front().IsUp(), "Expected an individual release");
        attempted.push_back(batch.front().code);
        return attempted.size() == 1 ? 0 : 1;
    });
    Require(!released, "Failed cleanup was not reported");
    Require(attempted == std::vector<KeyCode>{J, LEFTCTRL}, "Incorrect set of held keys");
    attempted.clear();
    Require(output.ReleaseAll([&](auto batch) {
        attempted.push_back(batch.front().code);
        return 1;
    }), "Retry failed");
    Require(attempted == std::vector<KeyCode>{J}, "Expected only the rejected release to be retried");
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

void LinuxShortWrite()
{
    const input_event events[3]{};
    int calls = 0;
    System::WriteInputEvents(events, [&](auto remaining) -> ssize_t {
        Require(++calls <= 3, "Too many writes");
        if (calls == 1)
        {
            errno = EINTR;
            return -1;
        }
        const int offset = calls == 2 ? 0 : 1;
        Require(remaining.data() == events + offset && remaining.size() == 3u - offset,
                "Incorrect retry after interruption or short write");
        return calls == 2 ? sizeof(input_event) : remaining.size_bytes();
    });
    Require(calls == 3, "Not all events were written");
}

void LinuxWriteFailure()
{
    const input_event event{};
    for (int result : {-1, 0, 1})
    {
        bool failed = false;
        int calls = 0;
        try
        {
            System::WriteInputEvents({&event, 1}, [&](auto) {
                Require(++calls == 1, "Retried a terminal write failure");
                errno = EIO;
                return result;
            });
        }
        catch (const std::runtime_error&)
        {
            failed = true;
        }
        Require(failed, "Failed or misaligned write was accepted");
    }
}
#endif
