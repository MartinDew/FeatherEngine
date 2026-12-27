# Feather Engine

An ECS-based game engine written in modern C++23, built entirely from C++20 named modules.

> **Work in progress.** Feather is under heavy development. APIs change without notice, many systems are stubs, and a lot does not work yet. It is not ready for building games. See [Status](#status).

## Highlights

- **ECS at the core.** The engine uses an ECS built on top of [flecs](https://github.com/SanderMertens/flecs) and exposed through the engine's reflection system.
- **Fully modular engine.** Every layer is a module that can be opt-outed.

## Architecture

The layers form a strict chain. Each is one directory, one xmake target and one module.

```
framework → math → reflection → core → resources → rendering → world → main (feather)
                                                      └─ modules/vex_renderer ─┘
```

| Layer | Contents |
| --- | --- |
| `framework` | Containers, `StaticString`, `Delegate`, `RID`, reflection descriptors, global allocator |
| `math` | Vectors, quaternions, matrices, colors, `Transform`, projections |
| `reflection` | `ClassDB`, `ClassInfo`, `Variant`, `Callable`, `VariantArray` |
| `core` | `Engine`, `DisplayServer` / `Window`, settings, filesystem, job scheduler, shared libraries |
| `resources` | `ResourceLoader`, mesh / texture / material / shader resources, extensions |
| `rendering` | `Renderer`, `NullRenderer`, `RenderScene`, `RenderingServer` |
| `world` | The Ecs implementation `World`, `WorldSim`, `EntityHandle`, ECS modules |
| `main` | The `feather` executable and main loop |
| `modules/*` | Optional modules, currently `vex_renderer` and `compatibility_renderer` |

How the layers work is described in the [documentation](docs/README.md).

## Prerequisites

| Requirement | Notes |
| --- | --- |
| [xmake](https://xmake.io) 2.9.0 or newer | Build system and package manager |
| A C++23 compiler with `import std;` support | See [Supported toolchains](#supported-toolchains) |
| Python 3 | Reflection code generation, standard library only |
| Git | Fetching packages |

### Linux system packages

The Vulkan backend of the Vex renderer needs the [Vulkan SDK](https://vulkan.lunarg.com) and a Vulkan-capable driver.

## Supported toolchains

| Platform | Toolchain | Status |
| --- | --- | --- |
| Linux | GCC 16 | Built in CI |
| Windows | clang-cl (LLVM 22) | Built in CI, static and shared module builds. |
| Windows | MSVC | Unsupported. Fails because it lacks #embed support |
| Linux | Clang with libc++ | Works locally, not in CI |
| Windows from Linux | `xwin` cross toolchain (clang-cl) | Builds, runtime under Wine is unreliable |
| Windows from Linux | MinGW | Builds, runtime under Wine is unreliable |
| macOS | Apple Clang | Not tested. Vex does not support Metal, so the renderer is disabled there. |

GCC releases before 16 and clang-cl 20 / 21 are known not to work. See [docs/build.md](docs/build.md) for details.

## Getting started

```sh
# Pick a mode: debug, releasedbg or release
xmake f -m debug --toolchain=gcc        # or clang, clang-cl
xmake -y
xmake run feather --demo # for a demo project
```

The first configure downloads and compiles every dependency, so expect it to take a while. The executable lands in `build/bin`.

### Running

```sh
xmake run feather --help
```

Useful flags:

| Flag | Effect |
| --- | --- |
| `--help` | Print usage |
| `--list-settings` | Print every setting with its current value |
| `--set key=value` | Set any setting by name |
| `--create-project` | Create a project's `.fproj` file when missing (editor builds) |
| `--window-mode=headless` | Run without a window or GPU |
| `--renderer=<name>` | Pick a registered renderer by class name |
| `--dump-db` | Print every registered class and exit |
| `--demo` | Build a small demo scene |

Feather looks for a TOML `.fproj` project file. The sibling [feather-example-project](https://github.com/MartinDew/feather-example-project) shows the expected layout.

### Build options

Set them with `xmake f --<option>=<value>`.

| Option | Default | Meaning |
| --- | --- | --- |
| `link_mode` | `static` | `static` links every module into the executable. `shared` builds each as a shared library. |
| `production` | off | Implies LTO, static C++ runtime and static dependencies |
| `editor_build` | on | Compile editor support (`EDITOR_BUILD=1`) |
| `double_precision` | off | Use `double` for `real_t` and the default vector types |
| `enable_exceptions` | off | Build with C++ exceptions (off by default) |
| `enable_sanitizers` | off | AddressSanitizer and UBSan (debug, LLVM) |
| `enable_vex_renderer` | on (off on macOS) | Build the Vex renderer module |
| `enable_compatibility_renderer` | on (off on macOS) | Build the OpenGL renderer for older GPUs |
| `vex_backend` | `auto` | `dx12` on Windows, `vulkan` elsewhere |

Each module also has an `enable_<name>` switch. The full list is in [docs/build.md](docs/build.md).

### Cross-compiling to Windows from Linux

```sh
python tools/cross/install_xwin.py --root ~/xwin
xmake f -p windows -a x64 --toolchain=xwin -m releasedbg
xmake build
```

## Status

Feather is an experiment in progress. Roughly:

| Area | State |
| --- | --- |
| Module layering, build system, CI | Working |
| Reflection, `Variant`, `Callable`, codegen | Working, still changing |
| flecs-backed `World` with reflected components | Working |
| Settings (registry, TOML project and user files, CLI) | Working |
| Headless mode | Working |
| Vex renderer (depth pre-pass, shadows, PBR forward) | Early, Vulkan on Linux is the most tested path |
| Compatibility renderer (OpenGL 3.3 / ES 3.0, PBR forward, no shadows) | Early, tested on Linux |
| Mesh loading | Working through assimp |
| Texture and material loading | Stubs |
| Project extensions on Windows | Partial, untested on a real Windows runtime |
| Editor | Not started |
| Scripting, audio, physics, input mapping | Not started |
| macOS | Untested |

Expect crashes, missing features and breaking changes.

## Built on

| Library | Used for |
| --- | --- |
| [flecs](https://github.com/SanderMertens/flecs) 4.2 | Entity component system |
| [SDL3](https://libsdl.org) | Windowing, input, platform layer |
| [Vex](https://github.com/Narvin-Chana/Vex) | Rendering hardware interface (Vulkan / DX12), optional module |
| [assimp](https://github.com/assimp/assimp) 6 | Mesh import |
| [RTM](https://github.com/nfrechette/rtm) | SIMD math |
| [toml++](https://github.com/marzer/tomlplusplus) | Project and user settings files |
| [taywee/args](https://github.com/Taywee/args) | Command-line parsing |
| [Slang](https://shader-slang.org) | Shaders |

## Contributing

Issues and pull requests are welcome. Format code with the pinned clang-format before submitting:

```sh
pip install clang-format==23.1.3
python tools/format/format_project.py
```

CI rejects unformatted code.

## License

No license has been chosen yet. Until one is added, all rights are reserved.
