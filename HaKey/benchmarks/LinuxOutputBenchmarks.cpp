#include <cerrno>
#include <charconv>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <exception>
#include <filesystem>
#include <latch>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>
#include <thread>
#include <vector>

#include <fcntl.h>
#include <linux/input.h>
#include <linux/uinput.h>
#include <poll.h>
#include <sys/ioctl.h>
#include <unistd.h>

import Core;
import KeyCode;
import KeyState;
import KeyDispatcher;
import KeyDispatcherFactory;
import System;

namespace
{
    using namespace HaKey;
    using namespace std::chrono;
    using Clock = steady_clock;

    void Check(bool success, const char* action)
    {
        if (!success)
            throw std::system_error(errno, std::generic_category(), action);
    }

    struct File
    {
        int fd = -1;
        ~File() { if (fd >= 0) close(fd); }
    };

    // Create a dedicated keyboard, then exclusively grab its own event node.
    // Never inject into or grab a physical keyboard or HaKey's running device.
    class TestKeyboard
    {
        File output, input;

    public:
        explicit TestKeyboard(std::span<const Core::Key> keys)
        {
            output.fd = open("/dev/uinput", O_WRONLY | O_CLOEXEC);
            Check(output.fd >= 0, "Open /dev/uinput");
            Check(ioctl(output.fd, UI_SET_EVBIT, EV_KEY) == 0, "Enable key events");
            for (const auto& key : keys)
                Check(ioctl(output.fd, UI_SET_KEYBIT, key.code) == 0, "Enable key code");
            uinput_setup setup{};
            setup.id.bustype = BUS_VIRTUAL;
            std::strcpy(setup.name, "HaKey Output Benchmark");
            Check(ioctl(output.fd, UI_DEV_SETUP, &setup) == 0, "Set up test keyboard");
            Check(ioctl(output.fd, UI_DEV_CREATE) == 0, "Create test keyboard");
            char name[128]{};
            Check(ioctl(output.fd, UI_GET_SYSNAME(sizeof(name)), name) >= 0, "Get test keyboard name");
            const auto directory = std::filesystem::path("/sys/devices/virtual/input") / name;
            for (int attempt = 0; attempt < 200 && input.fd < 0; ++attempt)
            {
                std::error_code error;
                for (const auto& entry : std::filesystem::directory_iterator(directory, error))
                {
                    const auto basename = entry.path().filename().string();
                    if (basename.starts_with("event"))
                        input.fd = open(("/dev/input/" + basename).c_str(), O_RDONLY | O_NONBLOCK | O_CLOEXEC);
                    if (input.fd >= 0) break;
                }
                if (input.fd < 0) std::this_thread::sleep_for(milliseconds(10));
            }
            if (input.fd < 0) throw std::runtime_error("Cannot open the test keyboard's event node");
            Check(ioctl(input.fd, EVIOCGRAB, 1) == 0, "Exclusively grab test keyboard");
        }

        ~TestKeyboard() { ioctl(output.fd, UI_DEV_DESTROY); }

        void Write(std::span<const input_event> events)
        {
            System::WriteInputEvents(events, [&](auto remaining) {
                return write(output.fd, remaining.data(), remaining.size_bytes());
            });
        }

        void Read(std::stop_token stop, std::vector<input_event>& received)
        {
            input_event buffer[64];
            for (;;)
            {
                // Only stop after an empty read made after the last write.
                const bool finished = !stop.stop_possible() || stop.stop_requested();
                const ssize_t bytes = read(input.fd, buffer, sizeof(buffer));
                if (bytes > 0)
                {
                    if (bytes % sizeof(input_event)) throw std::runtime_error("Partial input event");
                    received.insert(received.end(), buffer, buffer + bytes / sizeof(input_event));
                    continue;
                }
                if (bytes < 0 && errno == EINTR) continue;
                if (bytes < 0 && errno != EAGAIN) Check(false, "Read test keyboard");
                if (bytes == 0) throw std::runtime_error("Test keyboard disconnected");
                if (finished) return;
                pollfd descriptor{input.fd, POLLIN, 0};
                if (poll(&descriptor, 1, 2) < 0 && errno != EINTR) Check(false, "Poll test keyboard");
            }
        }
    };

    std::vector<Core::Key> Hotstring()
    {
        auto dispatcher = MakeDefaultDispatcher();
        for (auto code : {N_4, V, I})
        {
            dispatcher.Process({code, Down});
            dispatcher.Process({code, Up});
        }
        dispatcher.Process({D, Down});
        const auto& keys = dispatcher.Process({D, Up});
        if (keys.size() <= 1 || keys.front().code != D || keys.front().state != Up)
            throw std::runtime_error("Expected 4vid expansion on D release");
        return keys;
    }

    bool Matches(std::span<const input_event> received, std::span<const Core::Key> keys)
    {
        if (received.size() != 2 * keys.size()) return false;
        for (std::size_t i = 0; i < keys.size(); ++i)
            if (received[2*i].type != EV_KEY || received[2*i].code != keys[i].code ||
                received[2*i].value != keys[i].state || received[2*i+1].type != EV_SYN ||
                received[2*i+1].code != SYN_REPORT) return false;
        return true;
    }

    void RunTrials(TestKeyboard& device, std::span<const Core::Key> keys,
                   std::size_t batch, microseconds delay, int trials)
    {
        int passed = 0;
        Clock::duration elapsed{};
        std::vector<input_event> buffer(2 * batch);
        std::vector<input_event> received;
        received.reserve(2 * keys.size());
        const auto write = [&](auto events) { device.Write(events); };
        const auto sleep = [](auto deadline) { std::this_thread::sleep_until(deadline); };
        for (int i = 0; i < trials; ++i)
        {
            // Linux suppresses a release if the key isn't already down.
            // Drain the setup frame before timing the D-up expansion.
            const Core::Key press[] = {{D, Down}};
            System::LinuxKeyOutput{}.Write(press, write, Clock::now, sleep);
            received.clear();
            device.Read({}, received);
            if (!Matches(received, press))
                throw std::runtime_error("Missing initial D press");

            received.clear();
            std::latch ready(1);
            std::exception_ptr failure;
            std::jthread reader([&](std::stop_token stop) {
                ready.count_down();
                try { device.Read(stop, received); }
                catch (...) { failure = std::current_exception(); }
            });
            ready.wait();
            const auto start = Clock::now();
            System::LinuxKeyOutput{}.Write(keys, write, Clock::now, sleep, buffer, delay);
            elapsed += Clock::now() - start;
            reader.request_stop();
            reader.join();
            if (failure) std::rethrow_exception(failure);
            if (Matches(received, keys)) ++passed;
        }
        std::printf("%5zu %8d %5d/%-5d %10.2f\n", batch, static_cast<int>(delay.count()),
                    passed, trials, duration<double, std::milli>(elapsed).count() / trials);
        std::fflush(stdout);
    }
}

int main(int argc, char** argv)
{
    try
    {
        int trials = 30;
        if (argc > 1)
        {
            const std::string_view arg(argv[1]);
            const auto end = arg.data() + arg.size();
            const auto result = std::from_chars(arg.data(), end, trials);
            if (argc != 2 || result.ec != std::errc{} || result.ptr != end || trials < 1)
                throw std::invalid_argument("Usage: LinuxOutputBenchmarks [trials]");
        }
        const auto keys = Hotstring();
        TestKeyboard device(keys);
        std::printf("%zu key events on D release for 4vid.\n", keys.size());
        std::puts("Batch Delay us    Complete    Mean ms");
        for (auto batch : {8, 16, 24, 32})
            for (auto delay : {0, 50, 100, 150, 200, 250, 500})
                RunTrials(device, keys, batch, microseconds{delay}, trials);
    }
    catch (const std::exception& e)
    {
        std::fprintf(stderr, "%s\n", e.what());
        return 1;
    }
}
