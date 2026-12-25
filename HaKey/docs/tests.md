# HaKey tests

Run these commands from the HaKey project root. The tests simulate keyboard events, device setup and output failures without device access or elevated privileges.

## Linux

```sh
cmake --preset linux-debug
cmake --build --preset linux-debug
ctest --test-dir out/build/linux-debug --output-on-failure
```

## Windows

The Windows preset also includes the Windows key conversion tests.

```sh
cmake --preset x64-debug
cmake --build --preset x64-debug
ctest --test-dir out/build/x64-debug --output-on-failure
```

## Running individual tests

Run a group by label or a single case by name.

```sh
ctest --test-dir out/build/linux-debug --print-labels
ctest --test-dir out/build/linux-debug -L '^Linux$' --output-on-failure
ctest --test-dir out/build/linux-debug -R '^HeldKeyOutput$'
```

## VS Code

In VS Code, select the debug preset in CMake Tools, run **CMake: Configure**, build the tests and refresh Test Explorer. CMake supplies the source line for each case so the editor can show the Run Test icon beside the function.

## Adding tests

Group cases by topic. Each file supplies a CTest label, so `HotstringTests.cpp` uses `Hotstring`. Define each case as `void CaseName()` starting in column one. CMake discovers cases automatically. Register new files in [tests/CMakeLists.txt](../tests/CMakeLists.txt), placing platform-specific files in the matching platform block.
