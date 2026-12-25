#include "Keyboard.h"
#include "Require.h"

#include <algorithm>
#include <cerrno>
#include <chrono>
#include <linux/input.h>
#include <span>
#include <string>
#include <sys/types.h>
#include <vector>

import Layers;
import System;

using namespace HaKey;

void LinuxExtendedKeyCodes()
{
    struct Layer : Layers::BaseHotKeyLayer
    {
        Layer()
        {
            auto& binding = RegisterHotKey(F1);
            binding.Map(A, static_cast<KeyCode>(KEY_FN));
            binding.MapTap(B, static_cast<KeyCode>(KEY_MACRO1));
        }
    };
    Layer layer;
    std::vector<KeyCode> generated;
    layer.CollectOutputKeys(generated);

    std::vector<unsigned> enabled;
    int queries = 0;
    const bool queried = System::EnableLinuxKeyCodes([&](unsigned long request, unsigned long* bits) {
        constexpr unsigned word_bits = sizeof(*bits) * 8;
        const auto bytes = ((KEY_CNT + word_bits - 1) / word_bits) * sizeof(*bits);
        Require(request == EVIOCGBIT(EV_KEY, bytes), "Expected the selected device's key capabilities");
        Require(++queries <= 2, "Retried the capability query without progress");
        if (queries == 1)
        {
            errno = EINTR;
            return -1;
        }
        for (auto code : {KEY_A, KEY_ZOOMIN, KEY_MAX})
            bits[code / word_bits] |= 1UL << (code % word_bits);
        return static_cast<int>(bytes);
    }, generated, [&](unsigned code) { enabled.push_back(code); });

    Require(queried && queries == 2, "Did not read the supported key codes");
    for (auto code : {KEY_A, KEY_F12, KEY_FN, KEY_ZOOMIN, KEY_MACRO1, KEY_MAX})
        Require(std::ranges::count(enabled, unsigned(code)) == 1, "Expected each supported output exactly once");
    Require(std::ranges::find(enabled, KEY_MACRO2) == enabled.end(), "Advertised an unsupported extended key");
}

void FailedDeviceSelection()
{
    enum Failure { Success, CreateError, GrabUnavailable, GrabError, DeviceMissing };
    for (auto failure : {Success, CreateError, GrabUnavailable, GrabError, DeviceMissing})
    {
        std::string selection = "previous";
        bool prepared = false;
        bool grabbed = false;
        bool success = false;
        bool threw = false;
        try
        {
            success = System::SetupLinuxInputDevice([&] {
                if (failure == CreateError)
                    throw std::runtime_error("Failed to create virtual keyboard");
                if (failure == DeviceMissing)
                    return false;
                prepared = true;
                return true;
            }, [&] {
                Require(prepared, "Grabbed before creating the virtual keyboard");
                if (failure == GrabUnavailable)
                    return false;
                if (failure == GrabError)
                    throw std::runtime_error("Failed to grab device");
                grabbed = true;
                return true;
            }, [&] { selection = "selected"; });
        }
        catch (const std::runtime_error&)
        {
            threw = true;
        }

        Require(threw == (failure == CreateError || failure == GrabError), "Setup error handling changed");
        Require(success == (failure == Success) && grabbed == success, "Incorrect setup result");
        Require(selection == (success ? "selected" : "previous"), "Failed setup changed the saved selection");
    }
}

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

void LinuxInputBatchBoundaries()
{
    input_event events[19];
    for (int i = 0; i < 15; ++i)
        events[i] = {.type = EV_MSC, .code = MSC_SCAN, .value = i};
    events[15] = {.type = EV_KEY, .code = KEY_J, .value = 1};
    events[16] = {.type = EV_SYN, .code = SYN_REPORT};
    events[17] = {.type = EV_KEY, .code = KEY_J, .value = 0};
    events[18] = {.type = EV_SYN, .code = SYN_REPORT};

    System::LinuxInputSync sync;
    std::span<const input_event> queued{events};
    std::vector<input_event> forwarded;
    for (auto expected : {16u, 19u})
    {
        int reads = 0;
        const bool connected = System::ReadLinuxInputBatch(sync, "/dev/input/test",
            [&](std::span<input_event> buffer) -> ssize_t {
                Require(++reads == 1, "Read again before returning to poll");
                Require(buffer.size() == 16, "Expected room for sixteen input events");
                const auto available = queued.first(std::min(queued.size(), buffer.size()));
                std::ranges::copy(available, buffer.begin());
                queued = queued.subspan(available.size());
                return available.size_bytes();
            },
            [&](const input_event& event) { forwarded.push_back(event); },
            []() -> bool { throw std::logic_error("Reconciled a normal input batch"); });
        Require(connected && reads == 1 && forwarded.size() == expected,
                "Did not forward every event from the full or short read");
    }

    Require(std::ranges::equal(forwarded, events, [](const auto& a, const auto& b) {
        return a.type == b.type && a.code == b.code && a.value == b.value;
    }), "Changed event order across reads");
}

void LinuxInputBatchRecovery()
{
    const input_event events[] = {
        {.type = EV_KEY, .code = KEY_J, .value = 1},
        {.type = EV_SYN, .code = SYN_DROPPED},
        {.type = EV_KEY, .code = KEY_K, .value = 1},
        {.type = EV_SYN, .code = SYN_REPORT},
        {.type = EV_KEY, .code = KEY_CAPSLOCK, .value = 1},
        {.type = EV_SYN, .code = SYN_REPORT},
        {.type = EV_KEY, .code = KEY_CAPSLOCK, .value = 0},
        {.type = EV_SYN, .code = SYN_REPORT}
    };
    const input_event next[] = {
        {.type = EV_KEY, .code = KEY_J, .value = 0},
        {.type = EV_SYN, .code = SYN_REPORT}
    };
    constexpr int reconciled = -1;

    for (bool split : {false, true})
    {
        System::LinuxInputSync sync;
        std::vector<int> actions;
        auto read_batch = [&](std::span<const input_event> queued) {
            return System::ReadLinuxInputBatch(sync, "/dev/input/test",
                [&](std::span<input_event> buffer) -> ssize_t {
                    std::ranges::copy(queued, buffer.begin());
                    return queued.size_bytes();
                },
                [&](const input_event& event) { actions.push_back(event.code); },
                [&] { actions.push_back(reconciled); return true; });
        };

        std::span<const input_event> dropped_batch{events};
        if (split)
        {
            Require(read_batch(dropped_batch.first(3)), "Disconnected before recovery");
            Require(actions == std::vector<int>{KEY_J}, "Forwarded input while out of sync");
            dropped_batch = dropped_batch.subspan(3);
        }
        Require(read_batch(dropped_batch), "Disconnected after successful recovery");
        Require(actions == std::vector<int>{KEY_J, reconciled}, "Replayed stale input or missed recovery");
        Require(read_batch(next), "Disconnected on fresh input");
        Require(actions == std::vector<int>{KEY_J, reconciled, KEY_J, SYN_REPORT},
                "Did not resume forwarding on the next read");
    }
}

void LinuxInputBatchReadFailure()
{
    struct ReadResult
    {
        ssize_t bytes;
        int error;
        bool connected;
        bool throws = false;
    };
    const ReadResult results[] = {
        {-1, EINTR, true},
        {0, 0, false},
        {-1, ENODEV, false},
        {-1, EIO, false},
        {-1, EBADF, false, true},
        {sizeof(input_event) + 1, 0, false, true},
        {17 * sizeof(input_event), 0, false, true}
    };
    for (const auto& result : results)
    {
        System::LinuxInputSync sync;
        int reads = 0;
        bool connected = false;
        bool threw = false;
        try
        {
            connected = System::ReadLinuxInputBatch(sync, "/dev/input/test",
                [&](auto) {
                    Require(++reads == 1, "Retried the read before returning to poll");
                    errno = result.error;
                    return result.bytes;
                },
                [](const input_event&) { throw std::logic_error("Forwarded an invalid read"); },
                []() -> bool { throw std::logic_error("Reconciled an invalid read"); });
        }
        catch (const std::runtime_error&)
        {
            threw = true;
        }
        Require(reads == 1 && threw == result.throws && connected == result.connected,
                "Incorrect result for an interrupted, disconnected, or invalid read");
    }
}

void DroppedInput()
{
    System::LinuxInputSync sync;
    using Action = System::LinuxInputSync::Action;
    if (sync.Observe(EV_KEY, KEY_A) != Action::Forward ||
        sync.Observe(EV_SYN, SYN_DROPPED) != Action::Ignore ||
        sync.Observe(EV_KEY, KEY_A) != Action::Ignore ||
        sync.Observe(EV_SYN, SYN_DROPPED) != Action::Ignore ||
        sync.Observe(EV_LED, LED_CAPSL) != Action::Ignore ||
        sync.Observe(EV_SYN, SYN_REPORT) != Action::Reconcile ||
        sync.Observe(EV_KEY, KEY_B) != Action::Forward ||
        sync.Observe(EV_SYN, SYN_REPORT) != Action::Forward)
        throw std::runtime_error("Incorrect input recovery boundary");
}

void UnmatchedRepeats()
{
    Keyboard k;
    k.Expect(J, Repeat, {{J, Repeat}});
    k.Expect(J, Up, {{J, Up}});
    k.Expect(CAPSLOCK, Down, {});
    k.Expect(J, Down, {{LEFT, Down}});
    k.Expect(LEFT, Repeat, {});
    k.Expect(J, Up, {{LEFT, Up}});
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

void LinuxHotstringOutput()
{
    auto dispatcher = MakeDefaultDispatcher();
    for (auto code : {N_4, V, I, D})
    {
        dispatcher.Process({code, Down});
        if (code != D)
            dispatcher.Process({code, Up});
    }
    const std::span<const Core::Key> expansion = dispatcher.Process({D, Up});
    Require(expansion.size() > 64, "Expected a long hotstring expansion");

    // Test the empty, ordinary, exact-boundary and long output paths.
    constexpr std::size_t batch_size = 24;
    for (auto count : {std::size_t{0}, std::size_t{1}, batch_size, batch_size + 1, 2 * batch_size, expansion.size()})
    {
        const auto keys = expansion.first(count);
        std::size_t delivered = 0;
        std::size_t writes = 0;
        std::size_t pauses = 0;
        System::LinuxKeyOutput output;
        std::chrono::steady_clock::time_point time{};
        output.Write(keys, [&](std::span<const input_event> batch) {
            Require(writes == pauses, "Missing inter-batch callback");
            ++writes;
            Require(batch.size() == 2 * std::min(batch_size, count - delivered),
                    "Expected a bounded batch of complete key frames");
            for (std::size_t i = 0; i < batch.size(); i += 2)
            {
                const auto& key = keys[delivered++];
                Require(batch[i].type == EV_KEY && batch[i].code == key.code && batch[i].value == key.state,
                        "Changed the order or value of a replacement key");
                Require(batch[i + 1].type == EV_SYN && batch[i + 1].code == SYN_REPORT && batch[i + 1].value == 0,
                        "Missing key frame boundary");
            }
        }, [&] { return time; }, [&](auto deadline) {
            Require(deadline == time + std::chrono::microseconds{150}, "Unexpected output delay");
            time = deadline;
            Require(delivered < count && pauses + 1 == writes, "Unexpected inter-batch callback");
            ++pauses;
        });
        Require(delivered == count && writes == (count + batch_size - 1) / batch_size, "Truncated output");
        Require(pauses == (writes ? writes - 1 : 0), "Incorrect inter-batch callback count");
    }
}

void LinuxConsecutiveOutput()
{
    using namespace std::chrono;
    System::LinuxKeyOutput output;
    steady_clock::time_point time{};
    std::vector<std::size_t> batches;
    std::vector<steady_clock::duration> waits;
    const auto send = [&](std::size_t count) {
        const std::vector<Core::Key> keys(count, {A, Down});
        output.Write(keys, [&](auto batch) { batches.push_back(batch.size() / 2); },
            [&] { return time; }, [&](auto deadline) {
                waits.push_back(deadline - time);
                time = deadline;
            });
    };
    send(20);
    send(4);
    send(0);
    Require(waits.empty(), "Paused without pending keys");
    time += microseconds{50};
    send(25);
    time += microseconds{150};
    send(24);
    Require(batches == std::vector<std::size_t>{20, 4, 24, 1, 24}, "Incorrect burst boundaries");
    Require(waits == std::vector<steady_clock::duration>{microseconds{100}, microseconds{150}},
            "Did not account for elapsed time between sends");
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
