# Testing

The test suite is a GoogleTest runner (`feather_tests`) plus a Python unit test for the reflection codegen. Everything runs headless: no window, no GPU, `NullRenderer` only.

## Running

```sh
xmake f -m debug --tests=y -y     # the tests option adds gtest and the tests/ targets
xmake build -y
xmake test                        # one xmake test entry per area
./build/bin/feather_tests --gtest_filter='Reflection_Variant.*'   # a single suite
python -m unittest discover -s tests/codegen -v                   # codegen tests
```

CI configures every job with `--tests=y` and runs `xmake test` after the build, on Linux (gcc) and Windows (clang-cl). The Windows shared-module job builds without tests for now. The codegen tests run in their own job.

## Layout

| Path | Contents |
| --- | --- |
| `tests/runner/` | The `feather_tests` binary. `main.cpp` builds the engine singletons once; each area has a directory of `*_test.cpp` files. |
| `tests/test_types/` | The `test_types` module: reflected classes that exist only for tests (an abstract base, a concrete class with every property and method shape, a singleton, value types, an enum). It goes through the normal codegen like any engine module. |
| `tests/codegen/` | `unittest` tests for `tools/codegen/generate_reflection.py`. They use only the standard library. |
| `tests/projects/` | Minimal projects used by the smoke tests that run the real `feather` executable. |
| `tests/smoke/` | The `feather` smoke test entries (`add_tests` on the `feather` target); `tests/extension/` adds the extension one. |

## How the runner works

`ClassDB`, `EngineSettings`, `LaunchSettings`, `FileSystem`, `JobScheduler` and `ResourceLoader` are built once per process. A gtest `Environment` in `tests/runner/main.cpp` builds them in the order `Main` does, calls every `register_<module>_types()`, and clears `ClassDB` at teardown before anything those types reference goes away. Tests therefore share one engine state: a test that registers a setting, sets a settings layer, or changes anything else global must undo it before it returns.

`ProjectSettings` is the exception: `ProjectScope` and `ProjectSettingsScope` in `tests/runner/support/test_support.h` give a test its own instance and put a fresh one back afterwards.

A suite's name starts with its area (`Framework_`, `Math_`, `Reflection_`, `Core_`, `Resources_`, `Rendering_`, `World_`). `tests/runner/xmake.lua` registers one `xmake test` entry per prefix with a `--gtest_filter`, so a failure points at an area.

## Writing a test

Include gtest before the module imports; that order compiles on GCC, clang and clang-cl:

```cpp
#include <gtest/gtest.h>

import std;
import feather.test_types;   // re-exports the whole engine

TEST(Reflection_Variant, DefaultIsNil) {
	EXPECT_TRUE(feather::Variant().is_nil());
}
```

Put the file in the area's directory; `add_files("**.cpp")` picks it up.

### Death tests

`fassert` prints and calls `std::terminate`, so an asserting path is tested with `EXPECT_DEATH`. The engine builds without exceptions, so out-of-range access and other failures abort and are tested the same way. Name the suite with a `DeathTest` suffix (`Reflection_CallableDeathTest`) so gtest runs it first. The runner sets `death_test_style` to `threadsafe` because the job scheduler's workers are already running when a test starts, and `fork()` alone does not survive that.

### Reflected test classes

Add a class to `tests/test_types/` when a test needs a property or method shape the engine's own classes don't cover. Follow the engine's declaration rules (`FCLASS`/`FSTRUCT`, `[[get, set]]`, `[[method]]`, the `.gen.h` include under `#ifndef FEATHER_REFLECTION_PARSER`); see [reflection](architecture/reflection.md).

### Files and directories

Tests that touch disk create a unique directory under `std::filesystem::temp_directory_path()` and remove it afterwards.

## Toolchains

Build with GCC before pushing: it rejects module code that clang accepts. A Windows cross-build (`-p windows --toolchain=xwin`) compiles the runner but cannot run it under Wine, so Windows runtime coverage comes from CI.
