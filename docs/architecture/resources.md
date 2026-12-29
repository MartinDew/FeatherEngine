# Resources

A resource is an asset the engine loads and caches by path: meshes, textures, materials, shaders and extension libraries. Each has a `ResourceUID`, the path it came from, and a loaded flag.

## Lifetime

Resources are `RefCounted` and held through `Ref<T>`; a resource is freed when its last `Ref` (or a `Variant` holding one) goes. The count starts at 0 and only a `Ref` raises it, so an object that is never wrapped in one, such as a stack instance, is never deleted.

## Identity

A `ResourceUID` identifies an asset across runs, so a saved file can refer to a resource by uid and survive the asset being moved. A project file's uid is stored beside it as `resource/rid` in `<file>.import`, which belongs in version control and moves with the file. A file without one is given a random uid, so two branches that each add an asset don't pick the same one. When a copied `.import` repeats a uid, the first file to claim it keeps it and the other gets a new one. Nothing is written in demo mode or outside the project; those files keep one uid for the run. A resource made in code has a random uid that is never saved.

`RID` is unrelated: it is a handle that a server gives out for its own data, valid only while the engine runs.

## Registry

`ResourceRegistry` knows every live resource by uid, and which uid belongs to which file whether or not it is loaded: `get_path(uid)` gives the path to load. It holds plain pointers and never keeps a resource alive: a lookup takes a reference with `try_reference`, which fails for a resource already being destroyed, and `~Resource` removes its own entry. The registry is created on first use and never destroyed, because resources held by statics are freed after the engine's services are gone.

It announces what happens to resources through three `ThreadSafeDelegate`s:

| Delegate | Fires | Receives |
|---|---|---|
| `on_preload` | when `ResourceLoader` has created the resource, before it is filled | the resource, with its path and uid but no data |
| `on_load` | when the format loader has run and the resource is cached by path | the resource |
| `on_unload` | when no resource has the uid any more, including one made in code | the uid; the resource is gone |

A callback runs on the thread that caused the event. For `on_unload` that is whichever thread dropped the last `Ref`. A format loader can't report failure, so `on_load` means that it ran, not that the data is there. Subscribers remove themselves before they are destroyed, as `RenderingServer` does.

## Loading

`ResourceLoader` finds the loader for a file by its extension. A resource is loaded the first time it is requested, and later requests return the same one without running the format loader again, for as long as something references it. Once nothing does, it is freed, and the next request reads it from disk again. When the project starts, `index_project()` walks `res://`, gives every resource file its uid, and loads the files whose loader asks for immediate loading, which is how extensions get in before anything else runs; the loader keeps those alive for the whole run. The cache key is the path from `FileSystem::to_engine_path`, so every spelling of a file finds the same resource.

Loaders are reflected classes derived from `ResourceFormatLoader`. The loader creates one of each as it is registered, so adding a loader, from the engine or from a project library, is just registering the class.

## Project extensions

A project can ship a shared library that adds classes to the running engine: renderers, loaders, ECS modules and components. The library exports one C function:

```cpp
extern "C" Extension* _load_extension();    // allocate and return the Extension
```

A library without `_load_extension` is not a Feather extension and is ignored. The `Extension` names an entry point that the engine calls, and the entry point registers the library's classes with `ClassDB`.

Everything else follows from that registration. The settings registry, the world and the resource loader are subscribed to `ClassDB`, so the new classes' settings are registered, their ECS modules imported and their loaders created.

The library only creates the `Extension`; the engine deletes it when the last reference goes. With the [global allocator](framework.md#global-allocator) the library and the engine share one heap, so that is safe across binaries. The `Extension`'s destructor is the engine's, and the library is unmapped only after it has run. The loader keeps the library mapped until after `ClassDB` is cleared at shutdown ([Overview](overview.md#shutdown)).
