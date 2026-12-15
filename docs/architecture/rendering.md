# rendering

`feather.rendering` defines how a frame's visible state travels from the game to a GPU backend. It re-exports `feather.resources`. It contains no concrete GPU renderer: backends are `Renderer` subclasses found by name through `ClassDB`.

## Renderer

`Renderer` is an abstract reflected class (`FCLASS()`):

- `_render_scene(RenderScene capture)`: draw one snapshot (a reflected method, pure virtual).
- `_on_resize()`: pure virtual, called on the render side before a frame when the window was resized.
- `_compile_shader(Shader&)`: optional hook, reached through `RenderingServer::compile_shader`.

`Renderer` is constructed only by `ClassDB::create_object` and is a friend of `RenderingServer`. `NullRenderer` implements all three as no-ops; it is what a headless run uses, so a dedicated server needs neither a display nor a graphics driver. `VexRenderer` in `modules/vex_renderer` is the GPU implementation: it runs a depth pre-pass, a shadow pass (for shadow-casting lights), and a PBR forward pass, with bindless resources and vertex pulling. Its shaders under `raw_resources/shaders` are embedded into the binary at build time and a copy found on disk is preferred.

## Selecting a renderer

`RenderingServer::init()` (called from the `DefaultEngine` constructor) chooses the name: `NullRenderer` when `DisplayServer::is_headless()`, otherwise the `rendering/renderer` setting, otherwise the first concrete `Renderer` child that is not `NullRenderer`. The setting's allowed values are computed from `ClassDB::get_children_names("Renderer")`. It creates the object with `ClassDB::create_object<Renderer>` and registers a window-resize notification that sets a flag.

## RenderScene

`RenderScene` is a reflected per-frame snapshot: camera transform and projection, `CowVector<EntityRender>` (transform, shared `MeshData`, shared `Material`, shadow flags), `CowVector<Light>`, and `EnvironmentSettings`. The vectors are copy-on-write, so copying a scene is O(1) and the first write after a copy is the only one that clones. `Light` (`rendering/light.cppm`) is an `FSTRUCT` with a `LightType` (`Directional`, `Point`, `Spot`).

## RenderingServer: double buffering

`RenderingServer` owns the renderer and two `RenderScene` buffers (`_buffers`), a write index, a dirty flag, a `spinlock` and a condition variable.

Game thread, once per frame (driven by systems in `RenderingWorldModule`, see [world.md](world.md)):

1. `begin_scene_frame()` clears the write buffer.
2. `set_camera_transform`, `set_camera_projection`, `set_environment`, `add_entity`, `add_light` fill it; each call takes the spinlock.
3. `commit_scene_frame()` flips the write index (so the filled buffer becomes the read buffer), sets the dirty flag and notifies the render thread.

Render thread (`std::jthread`, started by `init()` when not headless and `rendering/single_thread` is false):

1. Waits on the condition variable for the dirty flag or a stop request.
2. If a resize was flagged, calls `Renderer::_on_resize()`.
3. Copies the read buffer under the lock (the O(1) COW copy) and calls `_render_scene` with the copy, so the game thread may immediately start writing the other buffer.

With `rendering/single_thread` there is no thread: `commit_scene_frame` calls `_render_scene` inline. A headless run starts no thread either, since the renderer is a no-op. `stop()` requests stop under the wait mutex (so the render thread cannot miss the wakeup), notifies and joins; the destructor also requests stop.

`RenderingServer::update(dt)` currently only checks that a renderer exists; frames are driven by `commit_scene_frame`.

## Settings

| Setting | Type | Meaning |
| --- | --- | --- |
| `rendering/renderer` | string | Backend class name; empty picks the first non-null renderer. Has a Machine user scope and the `--renderer` flag. |
| `rendering/single_thread` | bool | Render on the game thread (`--single-thread`). |
