#!/usr/bin/env bash
set -euo pipefail

if [[ $EUID -eq 0 && -n ${SUDO_USER:-} && $SUDO_USER != root ]]; then
    echo "Run this launcher without sudo; it elevates only the benchmark after building." >&2
    exit 1
fi

cd -- "$(dirname -- "$0")/.."
cmake --preset linux-release
cmake --build --preset linux-release --target LinuxOutputBenchmarks

benchmark=./out/build/linux-release/LinuxOutputBenchmarks
if [[ $EUID -eq 0 ]]; then
    exec "$benchmark" "$@"
fi
exec sudo -- "$benchmark" "$@"
