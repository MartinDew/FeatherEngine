# Testing

The suite is a GoogleTest runner, `feather_tests`, plus smoke tests that run the real `feather` executable and a Python unit test for the codegen. Everything runs headless, with `NullRenderer` only.

## Running

```sh
xmake f -m debug --tests=y -y     # adds gtest and the test targets
xmake build -y
xmake test                        # one entry per area, plus the smoke tests
./build/bin/feather_tests --gtest_filter='Reflection_Variant.*'   # a single suite
python -m unittest discover -s tests/codegen -v                   # codegen tests
```

CI configures every job except the Windows shared one with `--tests=y` and runs `xmake test` after the build. The codegen tests run in their own job.

## Layout

| Path | Contents |
| --- | --- |
| `tests/runner/` | The `feather_tests` binary, with a directory of `*_test.cpp` files per area. |
| `tests/test_types/` | The `test_types` module: reflected classes that exist only for tests. It goes through the normal codegen. |
| `tests/codegen/` | Standard-library `unittest` tests for the code generator. |
| `tests/smoke/`, `tests/extension/` | `add_tests` entries on the `feather` target that run the executable against the projects in `tests/projects/`. |

## One engine per process

The runner builds the engine services once, in the order `Main` does, and clears `ClassDB` at teardown. Tests share that state, so a test that registers a setting or changes a settings layer must undo it before it returns. `ProjectSettings` is the exception: `ProjectScope` and `ProjectSettingsScope` in `tests/runner/support/test_support.h` give a test its own instance and restore the previous one.

Suite names start with their area (`Framework_`, `Math_`, `Reflection_`, `Core_`, `Resources_`, `Rendering_`, `World_`), and `xmake test` runs one entry per prefix so a failure points at an area.

## Writing a test

Include gtest before the module imports; that order compiles on GCC, clang and clang-cl.

```cpp
#include <gtest/gtest.h>

import std;
import feather.test_types;   // re-exports the whole engine

TEST(Reflection_Variant, DefaultIsNil) {
	EXPECT_TRUE(feather::Variant().is_nil());
}
```

Put the file in its area's directory and it is picked up.

- **Death tests.** `fassert` terminates, and the engine builds without exceptions, so failing paths are tested with `EXPECT_DEATH`. End the suite name with `DeathTest` so gtest runs it first. The runner uses the `threadsafe` death test style, because the scheduler's workers are already running.
- **Reflected test classes.** Add one to `tests/test_types/` when a test needs a property or method shape the engine's classes don't cover. See [Reflection](architecture/reflection.md).
- **Files.** A test that touches disk uses `TempDir` from the support header.

A Windows cross-build compiles the runner but cannot run it under Wine, so Windows runtime coverage comes from CI.

## Known workaround: data behind functions

A shared Windows build gives dependents an empty API macro, so they never `dllimport`. A data member of an exported class then either fails to link or ends up as a separate copy in each binary. To work around it:

- State that a `test_types` class updates and a test reads, such as `TestFormatLoader::instantiate_count()`, sits behind a static function.
- `tests/runner/support/test_support.h` spells out the settings handles (`test_settings`) and `npos` (`test_npos`) instead of using the engine's own constants.

This is a workaround, not a design. The fix is to make the API macros import data for dependents. Then the accessors and the duplicated constants can go back to plain members and the engine's own names.
