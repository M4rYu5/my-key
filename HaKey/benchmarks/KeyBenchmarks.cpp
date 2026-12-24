#include <algorithm>
#include <array>
#include <chrono>
#include <cstdio>
#include <initializer_list>
#include <vector>

import KeyCode;
import KeyState;
import Core;
import KeyDispatcherFactory;

namespace
{
    using namespace HaKey;
    using Clock = std::chrono::steady_clock;
    constexpr int runs = 9;
    constexpr int eventsPerRun = 600000;
    constexpr int warmupCycles = 10000;

    template<std::size_t N>
    void Benchmark(const char* label, std::initializer_list<Core::Key> setup,
                   const Core::Key (&cycle)[N])
    {
        std::array<double, runs> samples{};
        std::size_t outputs = 0;
        static_assert(eventsPerRun % N == 0, "A run must contain whole cycles");
        constexpr auto cycles = eventsPerRun / N;

        for (auto& sample : samples)
        {
            auto dispatcher = MakeDefaultDispatcher();
            auto process = [&](Core::Key key) { return dispatcher.Process(key).size(); };

            for (auto key : setup)
                process(key);
            for (int i = 0; i < warmupCycles; ++i)
                for (auto key : cycle)
                    process(key);

            const auto start = Clock::now();
            for (std::size_t i = 0; i < cycles; ++i)
                for (auto key : cycle)
                    outputs += process(key);
            const std::chrono::duration<double, std::nano> elapsed = Clock::now() - start;
            sample = elapsed.count() / eventsPerRun;
        }

        std::sort(samples.begin(), samples.end());
        const double median = samples[runs / 2];
        std::printf("%-26s %12.2f %12.2f %12zu\n", label, median, 1000.0 / median, outputs / runs);
    }
}

int main()
{
    using namespace HaKey;
    std::printf("Median of %d runs, %d input events per run\n", runs, eventsPerRun);
    std::printf("%-26s %12s %12s %12s\n", "Scenario", "ns/event", "M events/s", "outputs/run");

    Benchmark("Unmapped J", {}, {{J, Down}, {J, Up}});
    Benchmark("J with Caps held", {{CAPSLOCK, Down}}, {{J, Down}, {J, Up}});
    Benchmark("Full Caps+J chord", {}, {{CAPSLOCK, Down}, {J, Down}, {J, Up}, {CAPSLOCK, Up}});
    Benchmark("Unmapped J repeat", {{J, Down}}, {{J, Repeat}});
    Benchmark("Mapped J repeat", {{CAPSLOCK, Down}, {J, Down}}, {{J, Repeat}});

    Benchmark("Mixed typing", {}, {
        {H, Down}, {H, Up}, {A, Down}, {A, Up}, {K, Down}, {K, Up},
        {E, Down}, {E, Up}, {Y, Down}, {Y, Up}, {SPACE, Down}, {SPACE, Up}});
    Benchmark("Right Shift held", {{RIGHTSHIFT, Down}}, {
        {A, Down}, {A, Up}, {B, Down}, {B, Up}, {C, Down}, {C, Up}});
    Benchmark("Caps+D+S held", {{CAPSLOCK, Down}, {D, Down}, {S, Down}}, {
        {J, Down}, {J, Up}, {K, Down}, {K, Up}});
    Benchmark("Partial hotstring", {}, {
        {N_4, Down}, {N_4, Up}, {V, Down}, {V, Up}, {I, Down}, {I, Up}, {X, Down}, {X, Up}});
    Benchmark("Full 4vid expansion", {}, {
        {N_4, Down}, {N_4, Up}, {V, Down}, {V, Up}, {I, Down}, {I, Up}, {D, Down}, {D, Up}});
}
