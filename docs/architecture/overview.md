# Architecture overview

Feather is built from C++20 named modules, one per top-level directory, named `feather.<directory>`. The modules form a chain: each one re-exports the one below it, so importing a layer gives you everything under it. The [README](../../README.md#architecture) lists what each layer holds.

Optional modules live under `modules/`. Nothing below `main` imports them. They register their classes in `ClassDB` and are found by name, which is how a renderer is chosen without the rendering layer knowing which ones exist.

Anything that can be described at runtime goes through [reflection](reflection.md). Settings, resource loaders, renderers and ECS modules are all classes that other code discovers in `ClassDB` instead of linking against.

## Startup

`Main` builds the engine services in a fixed order, and the order matters:

1. `ClassDB` first, then the settings registry, the command line parser, the project, the file system, the job scheduler and the resource loader. The settings registry and the resource loader subscribe to `ClassDB` events, so every class registered after that point gets its settings registered or its loader created.
2. The generated `register_<layer>_types()` functions register every class, parents before children, then the optional modules.
3. The command line is parsed once every setting is registered, so `--help` and `--list-settings` see them all.
4. The project's `.fproj` is located. Without one the engine exits, unless `--demo` was passed.
5. The `Project` settings layer is filled from the `.fproj` and the `User` layer from `user://`. The command line was applied earlier and still wins.
6. `DefaultEngine` is constructed: the window, the `RenderingServer`, which creates the renderer, and the `WorldSim`.
7. `DefaultEngine::run` indexes `res://`, which loads the project's extension libraries and registers their classes. Then `WorldSim::init` runs and the main loop starts.

A renderer has to come from the engine or a built-in module because the renderer is created before the project's extensions load.

## A frame

`DefaultEngine::run` loops until the window closes or a signal arrives:

1. The window pumps its events. A headless window has none, so only a signal ends the run.
2. Fixed-rate simulation runs in 1/60 s steps.
3. The world updates. Systems copy what is visible into the `RenderScene` and commit it.
4. The rendering server hands the committed scene to the renderer, on the render thread when there is one.

[Rendering](rendering.md) explains the hand-off between the two threads.

## Shutdown

1. The render thread is stopped and joined.
2. The engine is destroyed, taking the world, the rendering server and the window with it.
3. The player's settings are saved back to `user://`.
4. `ClassDB` is cleared, then the remaining services are destroyed in reverse order.

`ClassDB` is cleared before the services go away because classes from project extensions hold pointers into their library. The loader holds the extension libraries mapped until the very end, so the class descriptions are destroyed while the code they point at still exists.
