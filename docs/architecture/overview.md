# Architecture overview

FeatherEngine is a C++23 engine built entirely from C++20 named modules (`import std;`) and built with xmake. Each top-level directory is one xmake target and one module named `feather.<dir>`, built with the `feather.module` rule (see [build.md](../build.md)).

## Layers

The layers form a strict chain. Each module's primary interface re-exports the module below it, so importing a higher layer gives access to everything beneath it.

```mermaid
flowchart BT
    framework --> math --> reflection --> core --> resources --> rendering --> world --> main
    rendering --> vex_renderer["modules/vex_renderer"]
    vex_renderer --> main
```

| Layer | Owns |
| --- | --- |
| [framework](framework.md) | `StaticString`, `String`, `CowVector`, `Delegate`, `RID`, `spinlock`, `fassert`, the `FType<T>` descriptors, the global allocator. |
| [math](math.md) | Vectors, quaternions, matrices, colors, `Transform`, `Projection`, `MeshData`, on top of RTM. |
| [reflection](reflection.md) | `Reflected`, `ClassInfo`, `ClassDB`, `Variant`, `Callable`, `VariantArray`. |
| [core](core.md) | `Engine`, `DisplayServer`/`Window` (SDL3), `EngineSettings`, `LaunchSettings`, `ProjectSettings`, `FileSystem`, `JobScheduler`, `SharedLibrary`. |
| [resources](resources.md) | `ResourceLoader`, format loaders, `Mesh`, `Material`, `Shader`, `Texture`, `Extension`. |
| [rendering](rendering.md) | `Renderer`, `NullRenderer`, `RenderScene`, `RenderingServer`, `Light`. |
| [world](world.md) | The flecs-backed `World`, `WorldSim`, `EntityHandle`, `EcsModule`s. |
| main | The `feather` executable: `Main`, `DefaultEngine`, `register_modules()`. |
| modules/vex_renderer | `VexRenderer`, a `Renderer` built on the Vex RHI; found only by name through `ClassDB`, so no lower layer imports it. |

Dependencies between modules are expressed as xmake `add_deps` plus the `enable_<name>` option chain; `rendering` and `world` never import `vex_renderer`.

## Startup order

1. `main()` calls `feather::run`, which constructs `Main`. Its members are constructed in this order: `ClassDB`, `EngineSettings`, `LaunchSettings`, `ProjectSettings`, `FileSystem`, `JobScheduler`, `ResourceLoader`, `SettingsLoader`.
   - `EngineSettings` hooks `ClassDB::on_class_registered`, so any class that declares a static `_register_settings` registers its settings as it enters the database.
   - `ResourceLoader` subscribes to `on_subclass_registered("ResourceFormatLoader")`, so each reflected loader registers itself.
2. `Main::setup_db()` calls the generated `register_<layer>_types()` for framework, math, reflection, core, resources, rendering and world, in that order (parents before children), then `register_modules()`, which calls `register_vex_renderer()` when `FEATHER_VEX_RENDERER_ENABLED` is set. Settings are registered during this step.
3. `LaunchSettings::parse` runs after every startup setting is registered, so `--help` and `--list-settings` see them all and `--renderer` can list the registered renderers.
4. `ProjectSettings::init` locates the `.fproj` file. It fails unless `--demo` was passed, and `Main` then exits.
5. `SettingsLoader::load_project()` fills the `Project` layer from the `.fproj`, then `load_user()` fills the `User` layer from `user://`. The command line was applied in step 3 and still wins.
6. `DefaultEngine` is constructed: `DisplayServer`, `RenderingServer` and `WorldSim` as members, then `RenderingServer::init()` creates the renderer by name through `ClassDB` (`NullRenderer` when headless, else `rendering/renderer`, else the first concrete non-null `Renderer`). Because this precedes `index_project()`, a renderer must come from the engine or a built-in module.
7. `DefaultEngine::run`:
   1. `ResourceLoader::index_project()` indexes `res://`; project extension DLLs are loaded and their classes join `ClassDB`.
   2. Project and command-line values that matched no setting are reported.
   3. `--dump-db` prints `ClassDB` and returns.
   4. `WorldSim::init()` (see below).
   5. The demo scene is built if `--demo`; SIGINT/SIGTERM handlers are installed.
   6. The main loop starts.

### Load-bearing: `WorldSim::init` order

`WorldSim::init` registers every reflected value type as a flecs component, subscribes to `on_class_registered`, creates and activates the first scene, and only then subscribes to `on_subclass_registered("EcsModule")` and imports the `EcsModule` classes already present. The subscription fires immediately on every registration, so subscribing earlier would let a DLL's module import itself before the world exists. See [world.md](world.md).

## Per-frame flow

`DefaultEngine::run` loops until the window reports quit or a terminate signal arrives:

1. `Window::update()` pumps SDL events (a headless window has none, so only the signal ends the loop).
2. A fixed-step accumulator calls `WorldSim::fixed_update` in `Engine::simulation_time` (1/60 s) steps.
3. `WorldSim::update` calls flecs `progress()`. Systems in `RenderingWorldModule` run in the flecs PreStore phase (`Begin Render Scene`, `Fill Render Scene`, `Fill lights`: clear the write `RenderScene`, add camera, entities, lights) and the OnStore phase (`Commit Render Scene`: `RenderingServer::commit_scene_frame`).
4. `RenderingServer::update` runs.

`commit_scene_frame` flips the write index and sets a dirty flag. On the render thread (a `std::jthread`, started when not headless and not `--single-thread`), the wait on a condition variable wakes, `_on_resize()` runs if flagged, the read buffer is copied under the spinlock as an O(1) copy-on-write copy, and `Renderer::_render_scene` is called with it. With `rendering/single_thread` the scene is rendered inline inside `commit_scene_frame`. Details in [rendering.md](rendering.md).

## Teardown order

1. `DefaultEngine::run` calls `RenderingServer::stop()`, which requests stop and joins the render thread.
2. `DefaultEngine` is destroyed, tearing down `WorldSim` (which unsubscribes its `ClassDB` delegates), `RenderingServer` and `DisplayServer`.
3. `SettingsLoader::save_user()` writes the player's settings back to `user://`.
4. `unregister_modules()` runs at the end of the `Main` constructor.
5. `~Main` calls `ClassDB::clear()` first, then the members are destroyed in reverse order (`ResourceLoader` last among the engine services, which drops the cached `Extension` resources and unmaps their libraries).

### Load-bearing: `ClassDB::clear` before extension DLLs unmap

`ClassInfo` objects for classes registered by an extension hold function pointers and lifecycle hooks into that DLL. `ClassDB::clear()` runs in the `~Main` body, ahead of member destruction, so the `ClassInfo` destructors run while the code is still mapped. See [resources.md](resources.md) for the extension ABI.
