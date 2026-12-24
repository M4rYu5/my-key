# HaKey

HaKey is a C++ alternative to the personal AutoHotkey scripts in this repository.
It supports Linux and Windows. macOS support is not planned.

## Stack and layers

- C++20 with modules, built using CMake and Clang or Visual Studio on Windows.
- Naming conventions are closer to C# than conventional C++.
- Layers are hard-coded for personal use:
  - [HomeRowNavigation.cppm](key/layers/HomeRowNavigation.cppm) implements the
    CapsLock shortcuts from [homeRowNavigation.ahk](../scripts/homeRowNavigation.ahk).
  - [60KeyRemap.cppm](key/layers/60KeyRemap.cppm) implements the CapsLock and
    Right Shift shortcuts from [60pKeyRemap.ahk](../scripts/60pKeyRemap.ahk).
  - [StringReplaceLayer.cppm](key/layers/StringReplaceLayer.cppm) provides
    hotstring replacements.

Each layer registers its hotkeys in its constructor.
Registering the same hotkey again within a layer returns the existing binding.
Keep it by reference with `auto&`. Mapping the same source key again replaces
its previous mapping in that binding.

```cpp
auto& caps = RegisterHotKey(KeyCode::CAPSLOCK);
caps.Map(KeyCode::G, KeyCode::DELETE);
caps.MapTap(KeyCode::Q, KeyCode::PAUSE, KeyCode::LEFTCTRL, false);
```

`Map` holds the output until the source key is released.
`MapAction` runs a callback that takes `const Core::KeyOutput&` and can use
`Send`, `Tap` or `Type`. `MapTap` taps the output with an optional modifier.
Actions and taps repeat by default.
Passing `false` disables repeats for Ctrl+Break above.
When several bindings match the same press, held outputs and actions run in
layer and registration order. Repeats preserve that order and skip one-shot
actions. Modifiers that selected a binding stay suppressed for that source
key's repeats until you release them.
[BaseHotKeyLayer](key/layers/BaseHotKeyLayer.cppm) sends a single tap when an
unused hotkey is released, even when layers share it.

Linux device selection is configurable as described below.

## Build and run

Run these commands from the `HaKey` directory. The project requires CMake 3.30
or newer and a compiler supporting C++20 modules. The presets use Ninja.

### Install dependencies

- **Ubuntu-based distributions (APT)**

  ```sh
  sudo apt install cmake clang clang-tools ninja-build
  ```

- **Arch Linux (pacman)**

  ```sh
  sudo pacman -Syu --needed cmake clang ninja
  ```

### Linux debug build

```sh
cmake --preset linux-debug
cmake --build --preset linux-debug
./out/build/linux-debug/HaKey
```

### Regression tests

After building the Linux debug preset, run the dispatcher and system tests.
They simulate keyboard events, lock LED queries and output failures without
device access or elevated privileges.

```sh
ctest --test-dir out/build/linux-debug --output-on-failure
```

Run one case with `ctest --test-dir out/build/linux-debug -R '^HeldKeyOutput$'`.
In VS Code, select the debug preset in CMake Tools, run **CMake: Configure**,
build the tests and refresh Test Explorer. CMake supplies the source line for
each case so the editor can show the Run Test icon beside the function.

Define each case on its own line as `void CaseName()` starting in column one.
CMake generates the runner and CTest entries from these signatures. List
Linux-only cases after the target name in `add_hakey_tests` and guard their
definitions with `#if LINUX`.

### Release builds

| Platform and compiler | Configure | Build |
| --- | --- | --- |
| Windows (Visual Studio) | `cmake --preset x64-release` | `cmake --build --preset x64-release` |
| Windows (Clang) | `cmake --preset x64-release-clang` | `cmake --build --preset x64-release-clang` |
| Linux (Clang) | `cmake --preset linux-release` | `cmake --build --preset linux-release` |

Run the Linux release build with `./out/build/linux-release/HaKey`.

### Dispatcher benchmarks

Build the standalone target explicitly. Default builds and CTest skip it.

```sh
cmake --preset linux-release
cmake --build --preset linux-release --target KeyBenchmarks
./out/build/linux-release/KeyBenchmarks
```

The benchmark runs synthetic key events through the dispatcher and all layers
without opening a keyboard or sending OS events. It reports median time per
input event and throughput across nine warmed-up runs of 600,000 events each.
The full Caps+J chord counts as four input events. Other scenarios cover mixed
typing, held Right Shift, navigation with Caps+D+S held, a partial match
(`4vix`), and the complete `4vid` expansion. The expansion cost is averaged over
eight input events, including the final release that generates the replacement.
Check the output counts when comparing revisions, since changes in behavior
can affect timing.

For repeatable Linux comparisons, use the same release preset and optionally
pin each run to the same available CPU with `taskset -c 4 ./out/build/linux-release/KeyBenchmarks`.

## Linux settings

Settings are saved in `$XDG_CONFIG_HOME/HaKey/settings.ini`
(default: `~/.config/HaKey/settings.ini`).

```ini
[input]
device_path = "/dev/input/by-id/usb-BY_Tech_Gaming_Keyboard-event-kbd"
```

## Linux troubleshooting

### Input and uinput permissions

HaKey needs read access to the selected `/dev/input/eventN` device and write
access to `/dev/uinput`. If access is denied, it reports the required permissions.

For manual device inspection, use `cat /proc/bus/input/devices`. The optional
`input-utils` package also provides `input-events` to probe individual devices.

#### Run with sudo

You can run HaKey with `sudo`:

```sh
sudo ./out/build/linux-debug/HaKey
```

Running with `sudo` uses that process's configuration directory.

#### Run with pkexec

You can also run HaKey with `pkexec`. From the `HaKey` directory:

```sh
pkexec "$PWD/out/build/linux-debug/HaKey"
```

This runs HaKey as root and normally saves settings in
`/root/.config/HaKey/settings.ini`. Run it in a terminal to select the input
device on the first launch.

#### Notes

Other ways to grant device access, such as a dedicated service account with
targeted udev rules or a privileged helper, allow more limited permissions but
require more involved setup or code changes.

### Missing `/dev/uinput`

Try loading the kernel module:

```sh
sudo modprobe uinput
```

If the module is unavailable, use or install a kernel containing `uinput`.
On Kubuntu 25.04, the missing module may be supplied by the extra kernel modules
package:

```sh
sudo apt install linux-modules-extra-$(uname -r)
```

Reboot after installing the modules. Updating packages with
`sudo apt update && sudo apt upgrade` and rebooting can also help if an updated
kernel includes the missing module.
