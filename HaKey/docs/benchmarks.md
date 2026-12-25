# HaKey benchmarks

Run these commands from the HaKey project root. To build all benchmarks available on your platform, use the `HaKeyBenchmarks` target. Building a benchmark never runs it.

```sh
cmake --preset linux-release
cmake --build --preset linux-release --target HaKeyBenchmarks
```

## Dispatcher benchmarks

Build the standalone target explicitly. Default builds and CTest skip it.

```sh
cmake --preset linux-release
cmake --build --preset linux-release --target KeyBenchmarks
./out/build/linux-release/KeyBenchmarks
```

The benchmark runs synthetic key events through the dispatcher and all layers without opening a keyboard or sending OS events. It reports median time per input event and throughput across nine warmed-up runs of 600,000 events each. The full Caps+J chord counts as four input events. Other scenarios cover mixed typing, held Right Shift, navigation with Caps+D+S held, a partial match (`4vix`), and the complete `4vid` expansion. The expansion cost is averaged over eight input events, including the final release that generates the replacement. Check the output counts when comparing revisions, since changes in behavior can affect timing.

For repeatable Linux comparisons, use the same release preset and optionally pin each run to the same available CPU with `taskset -c 4 ./out/build/linux-release/KeyBenchmarks`.

## Linux hotstring output benchmark

Run the launcher without sudo. It builds the benchmark and requests elevated privileges only to run it.

```sh
./benchmarks/run-output-benchmark.sh 30
```

Or build and run it manually:

```sh
cmake --preset linux-release
cmake --build --preset linux-release --target LinuxOutputBenchmarks
sudo ./out/build/linux-release/LinuxOutputBenchmarks 30
```

The benchmark creates and exclusively grabs its own temporary virtual keyboard. It presses `D` before each trial, then times the release and the full `4vid` replacement. It compares every received key and synchronization frame with the expected sequence and reports complete trials and average send time. The argument sets the number of trials per setting (default 30).

The benchmark needs access to `/dev/uinput` and the test keyboard's event node. It measures delivery to an isolated reader. Verify the replacement in the target application before reducing the delay.
