# Core

The core module holds the services everything else relies on: settings, the command line, the project, file access, background jobs and the window.

## Settings

Every tunable value is a named setting such as `rendering/renderer`. A setting has a default, a description, an optional command-line flag, optional allowed values, and optionally a user scope that marks it as something the player may change. The default also fixes its type, and every later value must match.

### Layers

A setting holds one optional value per source, lowest precedence first:

**Default < Project < User < CommandLine**

The current value is the highest layer that has one. `clear_setting` drops a layer so the one below shows through, and `connect_changed` runs a callback when the current value changes. `User` only accepts settings with a user scope.

A Project or CommandLine value for a setting that is not registered yet, for example a project extension's setting written in the `.fproj`, is kept and applied when the setting registers. Whatever never matches is reported at startup.

### Registering and reading

A class registers its settings in a static `_register_settings()` method. The registry calls it for every class already in `ClassDB` and for every class registered later, so extension settings work the same way. Owners declare a typed handle once:

```cpp
static constexpr Setting<String> renderer_setting { "rendering/renderer" };

String name = renderer_setting.get();   // current value
renderer_setting.set("VexRenderer");    // User layer; fails without a user scope
```

## Project and user files

A project is a directory with a TOML `.fproj` file. The `Project` layer is read from it. The `User` layer is read from `machine.fsettings` and `roaming.fsettings` under `user://`, one file per setting scope, and written back when the engine exits. A file that failed to parse is never overwritten, and values for settings that never registered survive a save.

The project's `application/organization` and `application/name` settings name the `user://` directory, which is why the project is loaded before the user files.

## Command line

The parser is built from the settings registry: one flag per setting that declares one, `--set key=value` for any setting, `--list-settings`, and a positional project path. It has to run after every startup setting is registered. Parsed values go to the `CommandLine` layer.

## FileSystem

All disk access goes through `FileSystem`. Paths are plain UTF-8 `String`s (`get_file`, `get_base_dir`, `path_join`, `simplify_path` and the other path methods are on `String`), and the paths `FileSystem` returns use forward slashes. A path may start with a scheme, which is replaced by a real directory:

| Scheme | Root |
| --- | --- |
| `res://` | The project directory. |
| `engine://` | The directory holding the executable. |
| `user://` | The per-game data directory, named by organization and application. |

`to_disk_path` resolves a scheme path to a real one. `to_engine_path` goes the other way, and gives every spelling of one file the same string, which makes it a safe lookup key. The resource registry uses it for that.

## JobScheduler

`JobScheduler` runs a `Callable` on a worker thread at a priority (`High`, `Normal` or `Low`) and returns a `Job`. A `Job` is a shared handle: every copy can ask whether it is done, read the result, or wait for it. It is built on the `flight` coroutine scheduler.

## Window and engine

`Engine` is the abstract main loop; `DefaultEngine` in `main` implements it. `DisplayServer` owns the window. In headless mode it uses SDL's dummy video driver, so no display is needed and the run ends only on a signal.

`SharedLibrary` wraps loading a shared library and looking up symbols. The extension loader uses it ([Resources](resources.md)).
