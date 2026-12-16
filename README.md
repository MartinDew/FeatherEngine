# Feather Engine

An ECS-based game engine written in modern C++23, built entirely from C++20 named modules.

> **Work in progress.** Feather is under heavy development. APIs change without notice, many systems are stubs, and a lot does not work yet. It is not ready for building games. See [Status](#status).

## Highlights

- **ECS at the core.** The world is built on [flecs](https://github.com/SanderMertens/flecs) and exposed through the engine's reflection system instead of being hidden behind it. Reflected value types become flecs components automatically.
- **Runtime reflection.** `FCLASS` / `FSTRUCT` / `FENUM` annotations drive a Python code generator that produces type descriptors, a class database (`ClassDB`), a `Variant` type, and `Callable`s.
- **C++ modules only.** Every layer is a named module (`import std;`). Each layer re-exports the one below it.
- **Loadable project extensions.** Projects ship `.dll` / `.so` extensions whose reflected classes join the engine at runtime.
- **Pluggable renderers.** The renderer is selected by name through `ClassDB`. A headless `NullRenderer` is built in, and an optional [Vex](https://github.com/Narvin-Chana/Vex) renderer provides Vulkan and DirectX 12 backends with PBR shading and shadows.
- **Headless mode.** `--window-mode=headless` runs the engine with SDL's dummy video driver and no GPU, for servers and CI.
- **Math on RTM.** Vectors, quaternions and matrices compute through [RTM](https://github.com/nfrechette/rtm) SIMD while staying plain reflected structs. Single and double precision builds are supported.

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

xmake downloads and builds all of these for you.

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
| `world` | flecs-backed `World`, `WorldSim`, `EntityHandle`, ECS modules |
| `main` | The `feather` executable and main loop |
| `modules/*` | Optional modules, currently `vex_renderer` |

## Prerequisites

| Requirement | Notes |
| --- | --- |
| [xmake](https://xmake.io) 2.9.0 or newer | Build system and package manager |
| A C++23 compiler with `import std;` support | See [Supported toolchains](#supported-toolchains) |
| Python 3 | Reflection code generation, standard library only |
| CMake and Ninja | Used by xmake to build some dependencies |
| Git | Fetching packages |

### Linux system packages

SDL3 is built from source and needs the usual X11 / Wayland / audio development headers. On Debian or Ubuntu:

```sh
sudo apt-get install -y build-essential git cmake ninja-build pkg-config python3 \
  libgl1-mesa-dev libgles2-mesa-dev libegl1-mesa-dev libdrm-dev libgbm-dev \
  libx11-dev libxext-dev libxrandr-dev libxcursor-dev libxfixes-dev libxi-dev \
  libxss-dev libxtst-dev libxkbcommon-dev libwayland-dev libdecor-0-dev \
  libasound2-dev libpulse-dev libpipewire-0.3-dev libdbus-1-dev libudev-dev
```

The Vulkan backend of the Vex renderer also needs the [Vulkan SDK](https://vulkan.lunarg.com) and a Vulkan-capable driver.

### Windows

Install Visual Studio 2022 (or its Build Tools) with the C++ workload, and LLVM with `clang-cl`. The DirectX 12 backend needs no extra SDK. xmake fetches the Agility SDK.

## Supported toolchains

| Platform | Toolchain | Status |
| --- | --- | --- |
| Linux | GCC 16 | Built in CI |
| Windows | clang-cl (LLVM 22) | Built in CI, static and shared module builds |
| Linux | Clang with libc++ | Works locally, not in CI |
| Windows from Linux | `xwin` cross toolchain (clang-cl) | Builds, runtime under Wine is unreliable |
| Windows from Linux | MinGW | Builds, runtime under Wine is unreliable |
| macOS | Apple Clang | Not tested. Vex does not support Metal, so the renderer is disabled there. |

GCC releases before 16 and clang-cl 20 / 21 are known not to work. See [docs/build.md](docs/build.md) for details.

## Getting started

```sh
git clone --recursive https://github.com/MartinDew/FeatherEngine.git
cd FeatherEngine

# Pick a mode: debug, releasedbg or release
xmake f -m debug --toolchain=gcc        # or clang, clang-cl
xmake build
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
| Mesh loading | Working through assimp |
| Texture and material loading | Stubs |
| Project extensions on Windows | Partial, untested on a real Windows runtime |
| Editor | Not started |
| Scripting, audio, physics, input mapping | Not started |
| macOS | Untested |

Expect crashes, missing features and breaking changes.

## Contributing

Issues and pull requests are welcome, but the engine is moving fast, so please open an issue before starting anything large. Format code with the pinned clang-format before submitting:

```sh
pip install clang-format==23.1.3
python tools/format/format_project.py
```

CI rejects unformatted code.

## License

No license has been chosen yet. Until one is added, all rights are reserved.
