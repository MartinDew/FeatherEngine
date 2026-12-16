# Build system

FeatherEngine builds with xmake (2.9.0 or newer), C++23 with named modules and `import std;` (`build.c++.modules.std`). Reflection codegen needs `python3` (standard library only).

```sh
xmake f -m debug                  # modes: debug, releasedbg, release
xmake build                       # builds the default target, feather
xmake f -m debug --toolchain=gcc  # or clang, clang-cl
```

`debug` is `-O0` with symbols and `BETA`; `releasedbg` is `-O2` with symbols and `BETA`; `release` is `-O3` with `NDEBUG` and `PRODUCTION`, and sets `set_symbols("none")` globally so that `-rdynamic` keeps working for loaded project DLLs.

## Options

Defined in `xmake/options.lua` unless noted.

| Option | Default | Meaning |
| --- | --- | --- |
| `link_mode` | `static` | `static` or `shared`; sets the defaults of `static_modules` and `static_deps`. |
| `static_modules` | follows `link_mode` | Link the feather modules into the executable; off builds each as a shared library. |
| `static_deps` | follows `link_mode` | Build third-party dependencies static. Always off without `static_modules`. |
| `production` | off | Implies LTO and static C++ runtime. |
| `use_lto`, `static_cpp` | off, on (not macOS) | LTO; static C++ runtime (`MT`/`MTd` on MSVC). |
| `editor_build` | on | Defines `EDITOR_BUILD=1` or `0` globally. |
| `double_precision` | off | Defines `FEATHER_DOUBLE_PRECISION` (see [math.md](architecture/math.md)). |
| `enable_sanitizers` | off | ASan and UBSan (debug, LLVM). |
| `enable_exceptions` | off | C++ exceptions; off builds with `-fno-exceptions` (`/EHs-c-` and `_HAS_EXCEPTIONS=0` on MSVC). |
| `tests` | off | Includes `tests/` and requests `gtest`. |
| `enable_<module>` | on | One per module, category `feather_modules`; `add_deps` chains them (`enable_world` pulls in everything below it). `enable_vex_renderer` defaults off on macOS. |
| `vex_backend` | `auto` | `auto` (dx12 on Windows, vulkan elsewhere), `dx12` or `vulkan`. |
| `xwin_dir` | `~/xwin` | Sysroot for the xwin toolchain. |

Global defines (`EDITOR_BUILD`, `BETA`/`PRODUCTION`, `FEATHER_DOUBLE_PRECISION`) are identical for every target, because module BMIs are shared across targets and a mismatch is an ODR bug.

## Targets and the `feather.module` rule

Each directory (`framework`, `math`, `reflection`, `core`, `resources`, `rendering`, `world`, and `modules/*`) declares an `enable_<name>` option and a target `<name>` using the `feather.module` rule (`xmake/rules.lua`, logic in `xmake/modules/feather_module.lua`). The rule:

- globs `**.cppm` and `**.cpp`, excluding generated files, and adds the generated `register_<name>_types.gen.{cppm,cpp}` explicitly;
- sets the target kind from `static_modules` (static library or shared library in `build/bin`);
- defines `FEATHER_<NAME>_API` (empty when static; `dllexport` on Windows or default visibility elsewhere when shared) and `FMODULE_NAME="<name>"`;
- drops the `std` module objects from static archives, since the executable keeps its own;
- applies the shared compile flags from `feather_flags`, identical on every target so BMIs are reused.

The `feather` executable (`main/xmake.lua`) uses the `feather.binary` rule, which also applies `feather.link_modules`: it defines `FEATHER_<NAME>_ENABLED` for each enabled module (`main/modules.cpp` keys `register_vex_renderer()` off `FEATHER_VEX_RENDERER_ENABLED`) and links static module archives with whole-archive linking (`/WHOLEARCHIVE`, `-force_load`, `--whole-archive`, or a `linkgroups` whole group), so nothing is dropped. On Linux the executable links with `-rdynamic` and sets rpaths (`$ORIGIN`, `$ORIGIN/lib`, `$ORIGIN/runtime`) so dlopen'd project libraries resolve engine symbols. Static builds export symbols this way; shared builds export them through the module libraries.

## link_mode and process-global dependencies

- **Static modules** (the default): every module is a static archive linked into `feather`. Project DLLs resolve engine symbols against the executable.
- **Shared modules** (`--link_mode=shared`): each module is a shared library, third-party dependencies are shared too, and every binary gets its own copy of `alloc_overrides.cpp` (see below).

flecs and SDL3 hold process-global state (flecs' `ecs_os_api`, SDL's video and event state). In a static build they therefore link into the executable only: `core` and `world` add the packages with `links = {}`, so the module archives carry the headers but not the link line, and the `feather.binary` rule adds `flecs`, `assimp` and `sdl3` to the executable. On Windows and mingw (no `-rdynamic`) and in shared builds the packages link normally. `thirdparty/xmake.lua` makes flecs, assimp and SDL3 shared whenever `static_deps` is off, because a static copy per binary would duplicate that state. `feather.deploy_shared_deps` copies the runtime files of every shared package, including those of packages a dependency adds publicly, next to the executable; shaders are copied by `feather.deploy_shaders`.

## Reflection codegen

`feather.module`'s `on_config` runs `tools/codegen/generate_reflection.py` through `feather_codegen.run` and `depend.on_changed`, so it reruns only when a scanned source, any `tools/codegen/**.py` file, the arguments, or the file set changes (or an output is missing). For each module it writes next to the sources:

- `<header>.gen.h` for every header with `FCLASS`/`FSTRUCT`/`FENUM`: the `GEN_BODY` macro the `F*` macros expand into (they expand to nothing under `FEATHER_REFLECTION_PARSER`, which the generator defines while parsing);
- `register_<module>_types.gen.cppm`: the `:register_<module>_types` partition each module interface re-exports, holding the `FType`/`FEnum` specializations;
- `register_<module>_types.gen.cpp`: the `register_<module>_types()` function.

Generated files are not committed. Module-level target values control cross-module binding: `feather.external_bind` (framework and math, below reflection: types are described but registered elsewhere) and `feather.bind_dirs` (reflection lists `framework` and `math` and registers their enums). `generate_embedded_resources.py` embeds `raw_resources/` (the Slang shaders) for `vex_renderer` as `*.gen.h` byte arrays. Attributes and modifiers are described in [reflection.md](architecture/reflection.md).

## Global allocator

`framework/alloc_overrides.cpp` replaces global `new`/`delete`, routing them to `feather_alloc`/`feather_free` in the framework module ([framework.md](architecture/framework.md)). It must be compiled once into every binary that allocates: in static builds `framework` carries it and it ends up in `feather` whole-archive; in shared builds `feather_module.load` adds it to every module and `feather.binary` adds it to each executable. On Windows this keeps one heap across the executable and project DLLs.

## Third-party packages

`thirdparty/xmake.lua` requests flecs 4.2.0, assimp 6.0.5, rtm v2.3.1 and `libsdl3` 3.4.x with `system = false`, plus `vex` (and `directx12-agility`, `vulkan-headers`, `vulkan-loader` as the backend needs them) when `enable_vex_renderer` is on and `gtest` when `tests` is on. Local recipes in `thirdparty/packages` provide `flecs` (patched), `rtm` and `taywee_args` (with `.cppm` wrappers for `import rtm;` and `import args;`), `flight`, `vex` and a mingw `vulkan-loader` import library (assimp comes from the xmake-repo recipe). Debug mode requests debug packages.

## Cross-compiling for Windows (xwin)

`xmake/toolchains/xwin.lua` defines a toolchain that cross-compiles for Windows from Linux or macOS with `clang-cl` and `lld-link` over an xwin sysroot (`<xwin_dir>/sysroot`). Install the sysroot with `python tools/cross/install_xwin.py --root ~/xwin`, then:

```sh
xmake f -p windows -a x64 --toolchain=xwin -m releasedbg
```

The toolchain also loads the msvc toolchain, because xmake finds the MS STL `std.ixx` through it; the `xwin.std_modules` rule (a dependency of `feather.base`) attaches both to every target. LLVM comes from `llvm-config` or `--bin=<dir>`.

## Continuous integration

`.github/workflows/ci.yml` runs on pushes and pull requests to `master`:

- **format**: `tools/format/validate_format.py` with a pinned `clang-format`.
- **build**, for each of `debug`, `releasedbg`, `release`:
  - Linux: Ubuntu 24.04 in a `gcc:16.2` container (`--toolchain=gcc`), with the system packages SDL3 needs.
  - Windows: `clang-cl` from LLVM 22.1.8 with MSVC 17.14 (`--toolchain=clang-cl`).
  - Windows shared: one extra `debug` job with `--toolchain=clang-cl --link_mode=shared`.
  - The Windows jobs skip the Vulkan SDK setup: Windows builds the DX12 backend.

Each job runs `xmake f -m <mode> <toolchain>` then `xmake build -y`. Build the module changes with the GCC toolchain before pushing as well as clang, since module support differs between compilers.
