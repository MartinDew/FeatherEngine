# Resources

A resource is an asset the engine loads from a file and shares between everything that asks for it: meshes, textures, materials, shaders and extension libraries. Each has a `RID`, the path it came from, and a loaded flag.

## Lifetime

Resources are `RefCounted` and held through `Ref<T>`; a resource is freed when its last `Ref` (or a `Variant` holding one) goes. The count starts at 0 and only a `Ref` raises it, so an object that is never wrapped in one, such as a stack instance, is never deleted.

## Identity

A `RID` identifies an asset across runs, so a saved file can refer to a resource by RID and survive the asset being moved. A project file's RID is stored beside it as `resource/rid` in `<file>.import`, which belongs in version control and moves with the file. A symlink shares the RID and `.import` of its target. A file without one is given a random RID, so two branches that each add an asset don't pick the same one. When a copied `.import` repeats a RID, the first file to claim it keeps it and the other gets a new one. An `.import` that can't be parsed, such as one with merge conflict markers, is left alone and its file gets a temporary RID until it is fixed. Nothing is written in demo mode or outside the project; those files keep one RID for the run. A resource made in code has a random RID that is never saved.

`SID`, a server id, is unrelated: it is a handle that a server gives out for its own data, valid only while the engine runs. Meshes, textures, materials and shaders derive from `RenderResource`, which stores the SID the rendering server gives them. `get_sid()` is invalid until one is set, and always invalid for other resources.

## Registry

`ResourceRegistry` knows every live resource by RID, and which RID belongs to which file whether or not it is loaded: `get_path(rid)` gives the path to load. It holds plain pointers and never keeps a resource alive: a lookup takes a reference with `try_reference`, which fails for a resource already being destroyed, and a resource removes its own entry just before it is deleted. The registry is created on first use and never destroyed, because resources held by statics are freed after the engine's services are gone.

It announces what happens to resources through four `ThreadSafeDelegate`s:

| Delegate | Fires | Receives |
|---|---|---|
| `on_preload` | when `ResourceLoader` has created the resource, before it is filled | the resource, with its path and RID but no data |
| `on_load` | when the format loader has run and later loads of the file return the resource, or when a primitive mesh such as `BoxMesh` gets its first `Ref` | the resource |
| `on_unload` | when a resource with a valid SID is about to be deleted | the SID |
| `on_unload_rid` | when no live resource has the RID any more, including one made in code | the RID |

A callback runs on the thread that caused the event. For `on_unload` and `on_unload_rid` that is whichever thread dropped the last `Ref`, and the resource can no longer be looked up. Two resources can share a RID when a file is moved and loaded again while the first is held: each reports its own SID, but the RID is reported only when the one that kept it is freed. A format loader can't report failure, so `on_load` means that it ran, not that the data is there. Subscribers remove themselves before they are destroyed, as `RenderingServer` does.

## Loading

`ResourceLoader::load` takes a path or a `RID`. A `RID` is known once `index_project()` has run or its file has been loaded; a resource made in code is found only while something holds it. The loader finds the format loader for a file by its extension. A resource is loaded the first time it is requested, and later requests return the same one without running the format loader again, for as long as something references it. Once nothing does, it is freed, and the next request reads it from disk again. When the project starts, `index_project()` walks `res://`, skipping hidden files and directories, gives every resource file its RID, and loads the files whose loader asks for immediate loading, which is how extensions get in before anything else runs; the loader keeps those alive for the whole run. Files are told apart by their path from `FileSystem::to_engine_path`, so every spelling of a file finds the same resource.

Loaders are reflected classes derived from `ResourceFormatLoader`. The loader creates one of each as it is registered, so adding a loader, from the engine or from a project library, is just registering the class.

## Project extensions

A project can ship a shared library that adds classes to the running engine: renderers, loaders, ECS modules and components. A `.fextension` file, written in TOML, describes it. `index_project()` loads every one it finds, and libraries without one are never opened. [Building a project](../build.md#building-a-project) shows how to compile the library.

```toml
[extension]
name = "my_game"
type = "native"
entry = "register_my_game"

[libraries]
linux.x86_64 = "bin/libmy_game.so"
windows.x86_64 = "bin/my_game.dll"
```

| Key | Meaning |
|---|---|
| `extension/name` | The name shown in the log. |
| `extension/type` | `native` (the default) or `extension`, see below. |
| `extension/entry` | The function the engine calls once the library is open. |
| `libraries/<platform>/<arch>` | The library for one platform, relative to the `.fextension` file. Platforms are `linux`, `windows` and `macos`; architectures are `x86_64` and `arm64`. |

`ExtensionType` has two values:

- `Native` uses the engine's C++ ABI. The library has to be built with the same compiler, build mode and options as the engine.
- `Extension` is for libraries that use a C ABI. The engine has no C API yet, so loading one reports an error.

The entry function takes no arguments and registers the library's classes with `ClassDB`:

```cpp
extern "C" FEATHER_MY_GAME_API void register_my_game() {
	register_my_game_types();
}
```

Everything else follows from that registration. The settings registry, the world and the resource loader are subscribed to `ClassDB`, so the new classes' settings are registered, their ECS modules imported and their loaders created.

The engine creates the `Extension` and holds it for the whole run. The library stays mapped until after `ClassDB` is cleared at shutdown ([Overview](overview.md#shutdown)).
