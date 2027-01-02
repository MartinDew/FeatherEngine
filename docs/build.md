# Build system

Feather builds with xmake, C++23 named modules and `import std;`. The [README](../README.md#getting-started) covers the commands and the options; this page explains how the build is organized and why.

## Options

The [README](../README.md#build-options) lists the common options. The rest:

| Option | Meaning |
| --- | --- |
| `static_modules`, `static_deps` | Follow `link_mode`. `static_modules` off builds each module as a shared library, and `static_deps` is always off without it. |
| `use_lto`, `static_cpp` | LTO and the static C++ runtime. `production` turns both on. `static_cpp` follows `link_mode` unless given, so shared modules use the dynamic runtime by default: a static one per DLL would give each its own heap, stderr and abort handling. |
| `tests` | Includes `tests/` and requests `gtest`. |
| `enable_<module>` | One per module. `enable_vex_renderer` defaults off on macOS. |
| `xwin_dir` | The xwin sysroot, `~/xwin` by default. |

## Toolchains

Feather needs a compiler with `import std;` support. GCC before 16 and clang-cl 20 and 21 are known not to work, and MSVC fails because it lacks `#embed`. CI builds with GCC 16 on Linux and clang-cl 22 on Windows.

## Modes

`debug` is `-O0` with symbols. `releasedbg` is `-O2` with symbols. `release` is `-O3` with `NDEBUG` and `PRODUCTION`, and removes symbols globally so `-rdynamic` keeps working for loaded project libraries.

The `feather.base` rule defines `EDITOR_BUILD`, `BETA`/`PRODUCTION` and `FEATHER_DOUBLE_PRECISION` identically for every target, including project libraries. Module BMIs are shared between targets, so a mismatch would be an ODR bug.

## Modules

Each directory declares an `enable_<name>` option and a target using the `feather.module` rule (`xmake/rules.lua`). The options chain through `add_deps`, so `enable_world` pulls in everything below it. The rule:

- globs the sources, minus generated files, and adds the generated registration files;
- builds a static library, or a shared one when `static_modules` is off;
- defines `FEATHER_<NAME>_API` (empty when static, export attributes when shared) and `FMODULE_NAME`;
- applies the same compile flags as every other target so BMIs are reused.

The `feather` executable uses the `feather.binary` rule. It defines `FEATHER_<NAME>_ENABLED` for each enabled module, which `main/modules.cpp` uses to register the optional ones, and links static module archives whole-archive so no registration is dropped. On Linux it links with `-rdynamic` and sets rpaths so project libraries find the engine's symbols. The static C++ runtime is left out of those exports: a shared library that throws, as Slang does on a shader error, has to use one runtime throughout.

## Building a project

A project's code is compiled together with the engine, from the project's own directory. Its `xmake.lua` includes a Feather checkout and declares a target with the `feather.extension` rule:

```lua
set_project("my_game")
includes("../FeatherEngine")

target("my_game")
    add_rules("feather.extension")
```

```
my_game/
├── my_game.fproj
├── my_game.fextension
├── xmake.lua
└── src/
    ├── my_game.cppm      # export module my_game;
    └── my_game.cpp
```

The sources in `src/` form one C++ module, which re-exports the partition the codegen writes:

```cpp
export module my_game;
export import :register_my_game_types;
```

Then, from the project directory:

```sh
xmake f -m debug --toolchain=gcc
xmake
xmake run -w . feather
```

The library is written to `bin/`, where the [`.fextension` file](architecture/resources.md#project-extensions) points to it. The engine is built into the project's `build/` directory with the same compiler, mode and options, and every engine option works from there. Headers and API macros follow the engine's modules: reflected classes use `FEATHER_MY_GAME_API`, and the codegen runs during configure.

On Windows, configure with `--link_mode=shared`. A static engine executable exports no symbols for the library to link against.

## Static and shared modules

With `link_mode=static` (the default) every module is an archive linked into `feather`, and project libraries resolve engine symbols against the executable. With `link_mode=shared` each module and each third-party dependency is a shared library.

flecs and SDL3 keep process-global state, so a static build links them into the executable only. `core` and `world` add the packages without a link line, and the `feather.binary` rule adds them to the executable. A static copy per binary would duplicate that state, so `thirdparty/xmake.lua` builds them shared whenever `static_deps` is off. `feather.deploy_shared_deps` copies the runtime files of every shared package, including those a dependency adds publicly, next to the executable.

## Reflection codegen

`feather.module` runs `tools/codegen/generate_reflection.py` during configure. It reruns only when a scanned source, a codegen script, its arguments or the file set changes. Per module it writes, next to the sources:

- `<header>.gen.h` for each header with reflected declarations;
- `register_<module>_types.gen.cppm` and `.cpp`, holding the descriptors and the registration function.

Generated files are not committed. Two target values control binding across layers: `feather.external_bind` marks a module, such as framework or math, whose types are described but registered by a layer above it, and `feather.bind_dirs` lists the directories a layer registers on their behalf. See [Reflection](architecture/reflection.md) for the annotations.

## Global allocator

`framework/alloc_overrides.cpp` routes global `new` and `delete` to one heap ([Framework](architecture/framework.md#global-allocator)). It must be compiled into every binary exactly once: static builds get it from `framework`, shared builds add it to each module and executable.

## Third-party packages

`thirdparty/xmake.lua` requests the dependencies listed in the README, plus `gtest` when tests are on. Local recipes in `thirdparty/packages` cover the ones xmake-repo does not provide or needs patched, and provide `import` wrappers for RTM and taywee/args.

## Cross-compiling for Windows

`xmake/toolchains/xwin.lua` cross-compiles with `clang-cl` and `lld-link` over an xwin sysroot, installed by `tools/cross/install_xwin.py`. It also loads the msvc toolchain, because xmake finds the MS STL `std.ixx` through it.

## CI

`.github/workflows/ci.yml` checks formatting, then builds `debug`, `releasedbg` and `release` on Linux (GCC in a container) and Windows (clang-cl), plus one shared-module debug build on Windows. Tests run after the binaries are uploaded, so the published artifact never contains them. The Windows jobs skip the Vulkan SDK setup, since Windows builds the DX12 backend.

Build with GCC before pushing as well as clang: module support differs between compilers, and GCC rejects some code clang accepts.
