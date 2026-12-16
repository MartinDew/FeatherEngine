# core

`feather.core` holds engine-wide services: settings, the command line, project location, file access, background jobs, the window and the abstract `Engine`. It re-exports `feather.reflection`. Third-party dependencies: SDL3 (window, shared libraries, pref paths), `taywee_args` (command line) and `flight` (job scheduler).

## Settings registry

`EngineSettings` is a singleton registry of named settings. Every setting is a `SettingInfo` with:

- `name`, written `"category/key"` (for example `rendering/renderer`); the category groups the setting in `--help` and `--list-settings`.
- `default_value`, a `Variant` that also fixes the setting's type; every later value must be the same `VariantType`.
- `description`, `cli_long`/`cli_short` (an empty `cli_long` exposes the setting only through `--set`), an optional `get_allowed_values` (evaluated on use, so it can list classes registered later), `restart_required`, and an optional `user_scope` (`SettingScope::Machine` or `Roaming`) that marks the setting as one the player may change.

### Layers

A setting holds one optional value per `SettingSource`, lowest precedence first:

**Default < Project < User < CommandLine**

The current value is the highest layer that has one (`get_setting_source` reports which). `Default` is always set and cannot be changed or cleared. `User` is accepted only for settings with a `user_scope`. `set_setting` brings the value to the setting's type (text, an INT for a FLOAT, a numeric array for a vector) and checks allowed values, failing when either can't be done; `set_setting_from_string` is the same with a STRING value. `clear_setting` drops a layer so a lower one shows through. `connect_changed` registers a callback that fires when the current value changes. A Project or CommandLine value for a name that is not registered yet (a project extension's setting in the `.fproj` or a `--set`) is held and applied when the setting registers; `get_unconsumed_overrides` lists the ones that never matched, with their layer.

### Registering and reading

A class declares `[[method]] static void _register_settings()` and registers its settings there. `EngineSettings` calls it for every class already in `ClassDB` when it is constructed and for every class registered afterwards, which includes classes from project extensions. Owners declare a typed handle once:

```cpp
static constexpr Setting<String> renderer_setting { "rendering/renderer" };
...
String name = renderer_setting.get();            // current value
renderer_setting.set("VexRenderer");             // User layer; fails without a user_scope
```

Engine settings: `engine/editor` (editor builds), `engine/demo` and `engine/dump_db` (non-production builds), `display/window_mode` (`windowed` or `headless`), `rendering/renderer`, `rendering/single_thread`, `application/organization` and `application/name`.

## SettingsLoader

Fills the `Project` layer from the project's `.fproj` and the `User` layer from the player's `user://machine.fsettings` and `user://roaming.fsettings`, one per `SettingScope`. All three are TOML (`TomlSerializer`). `Main` calls `load_project()` after `ProjectSettings::init` and `load_user()` after it, because the project file may set the application names that name `user://`; `save_user()` writes the player's values back on exit. A file that failed to parse is never saved over, and values for settings that never registered survive a save. Editor builds also have `--create-project` (with `--new-project-name`), which writes a missing `.fproj` from the `Project` layer.

## LaunchSettings

`LaunchSettings::parse(argc, argv)` builds a parser from the registry: a positional project path, `--help`, `--set key=value` (any setting by name), `--list-settings`, and one flag per setting that has a `cli_long`, grouped by category. Boolean settings accept an implicit `true`. Flags for settings nobody registered are skipped with a warning. Parsed values are written to the `CommandLine` layer. It must run after every startup setting is registered, which `Main` guarantees by calling it after `setup_db()`. It returns `Ok`, `ExitSuccess` (help, list) or `ExitFailure`.

## ProjectSettings

A reflected singleton. `init(path)` makes the project path absolute, requires the directory to exist and finds the `.fproj` file whose stem is the project name. It also exposes `get_organization()` and `get_application_name()` (the `application/name` setting, else the project name, else `untitled`), which together name the game's `user://` directory.

## FileSystem

A reflected singleton through which all disk access goes. Paths may start with a scheme, which `to_disk_path` swaps for a real directory; every operation converts the path first.

| Scheme | Root |
| --- | --- |
| `res://` | The project directory (`ProjectSettings::get_project_path()`). |
| `engine://` | The directory holding the `feather` executable (SDL's base path). |
| `user://` | The per-game data directory from SDL's pref path, named by organization and application. |

`to_engine_path` is the inverse: a path under a scheme root becomes `scheme://rest`, otherwise the resolved absolute path, so every spelling of one file yields one string (used as the resource cache key). `is_within_project` checks that a path resolves inside the project. Operations include `exists`, `is_file`, `is_directory`, `read_bytes`, `read_text`, `write_bytes`, `write_text`, `file_size`, `last_write_time`, `create_directories`, `copy`, `rename`, `remove`, `remove_all` and `list_directory`; `get_home`, `get_pref` and `get_editor_data_path` are static. Scheme roots are cached and rebuilt only when the project path or user directory changes.

## JobScheduler

A reflected singleton that wraps `flight::Scheduler` (a coroutine-based work scheduler with worker threads). `schedule(callable, priority)` and `schedule_with(callable, args, priority)` run a `Callable` and return a `Job`; `fire_and_forget` discards the result. `JobPriority` is `High`, `Normal`, `Low` (workers drain High first). A `Job` is a `Variant`-held handle: copies share the work, `is_done()`, `get_result()` (NIL while running) and `wait()` read it, and the first reader caches the result so every copy sees it. `reserve_thread` and `drop_thread` adjust the reserved thread count.

## Engine, DisplayServer, Window, SharedLibrary

- `Engine`: abstract base with `run()`, the static `simulation_time` (1/60 s) and `get_current_delta_time()`. `DefaultEngine` in `main` implements it.
- `DisplayServer` owns the main `Window` (SDL3) and `is_headless()`, which follows `display/window_mode`. Headless sets SDL's `dummy` video driver; a headless run has no window events, so it ends only through a signal.
- `Window` exposes notifications such as `WINDOW_RESIZED` through `register_notification`.
- `SharedLibrary` wraps `SDL_LoadObject`/`SDL_LoadFunction`: `load`, `get_symbol` (as a `Callable`) and `get_typed_symbol<Fn>`. It is what the extension loader uses ([resources.md](resources.md)).
