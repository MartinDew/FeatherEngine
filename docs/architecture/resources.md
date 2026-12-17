# Resources

A resource is an asset the engine loads and caches by path: meshes, textures, materials, shaders and extension libraries. Each has a random `ResourceUID`, the path it came from, and a loaded flag.

## Lifetime

Resources are `RefCounted` and held through `Ref<T>`; a resource is freed when its last `Ref` (or a `Variant` holding one) goes. The path cache and `Resource::find_by_uid` hold raw pointers and never keep a resource alive: a lookup takes a reference with `try_reference`, which fails for a resource already being destroyed, and `~Resource` removes its own entries. A resource nobody references is loaded again on the next request. The count starts at 0 and only a `Ref` raises it, so an object that is never wrapped in one, such as a stack instance, is never deleted.

## Loading

`ResourceLoader` finds the loader for a file by its extension. A resource is loaded the first time it is requested. When the project starts, `index_project()` walks `res://` and loads the files whose loader asks for immediate loading, which is how extensions get in before anything else runs; the loader keeps those alive for the whole run. The cache key is the path from `FileSystem::to_engine_path`, so every spelling of a file finds the same resource.

Loaders are reflected classes derived from `ResourceFormatLoader`. The loader creates one of each as it is registered, so adding a loader, from the engine or from a project library, is just registering the class.

## Project extensions

A project can ship a shared library that adds classes to the running engine: renderers, loaders, ECS modules and components. The library exports two C functions:

```cpp
extern "C" Extension* _load_extension();           // allocate and return the Extension
extern "C" void _destroy_extension(Extension*);    // delete it, inside the library
```

A library without `_load_extension` is not a Feather extension and is ignored. One with `_load_extension` but no `_destroy_extension` is rejected. The `Extension` names an entry point that the engine calls, and the entry point registers the library's classes with `ClassDB`.

Everything else follows from that registration. The settings registry, the world and the resource loader are subscribed to `ClassDB`, so the new classes' settings are registered, their ECS modules imported and their loaders created.

When the last reference to the extension goes, `Extension` calls `_destroy_extension`, so the library that allocated it also frees it, and the library stays mapped for the whole call. With the [global allocator](framework.md#global-allocator) this is safe across binaries. The loader keeps the library mapped until after `ClassDB` is cleared at shutdown ([Overview](overview.md#shutdown)).
