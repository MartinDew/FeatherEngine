# resources

`feather.resources` loads and caches assets and defines the engine's resource types. It re-exports `feather.core` and links assimp for mesh import.

## Types

`Resource` is the base class (a `RID`, a path and `is_loaded()`). Concrete types: `Mesh` (with a `ComplexMesh` flattened to `MeshData` and a `BoxMesh`), `Shader`, `Material` with `PBRMaterial` and `ShaderMaterial`, `Texture`, and `Extension`.

## ResourceLoader

`ResourceLoader` is a reflected singleton constructed by `Main` after `ClassDB`. Its constructor subscribes to `ClassDB::on_subclass_registered("ResourceFormatLoader")`, creating every reflected loader with `ClassDB::create_object` and adding it with `add_resource_format_loader`. A loader registered later, including one from a project DLL, is picked up the same way.

- `load(path)` localizes the path through `FileSystem`, builds a cache key with `globalize_path`, and returns the cached resource or finds the loader whose `recognize_extension` accepts the file extension. The flow is `instantiate(path)` (a resource with its path set but no data), then `load(resource, path)`. A resource indexed but not yet loaded is loaded on first request.
- `index_project()` walks `res://` recursively through `FileSystem`, instantiates a resource for every file a loader recognizes, assigns each a `RID` (`generate_rid`) and caches it by path. A loader whose `requires_immediate_load()` is true is loaded right away (extensions are).
- `register_resource` adds a resource built in code to the cache.

A loader derives from `ResourceFormatLoader` (reflected, abstract) and implements `recognize_extension`, `instantiate` and `load`. Built-in loaders: `ExtensionFormatLoader` (`dll`, `so`, `dylib`), `MeshFormatLoader` (assimp), `TextureFormatLoader` and `MaterialFormatLoader`.

## Project extensions

A project can ship a shared library that adds classes (renderers, loaders, `EcsModule`s, components) to the running engine. `ExtensionFormatLoader::instantiate` opens it with `SharedLibrary` and requires two exported C symbols:

```cpp
extern "C" Extension* _load_extension();           // allocate and return the Extension
extern "C" void _destroy_extension(Extension*);    // delete it, inside the library
```

- A library without `_load_extension` is not a Feather extension and is ignored silently. One with `_load_extension` but no `_destroy_extension` is rejected.
- The `Extension` carries a name and an entry-point symbol name. `load` resolves the entry point as a `Callable` and calls it; the entry point registers the library's classes with `ClassDB` (through the generated `register_<module>_types`).
- The `Extension` is deleted by calling `_destroy_extension`, so allocation and deallocation happen in the same binary. The returned `shared_ptr` captures the library handle in its deleter, keeping the library mapped for the whole destroy call. Cross-binary heap use is also made safe by the global allocator ([framework.md](framework.md)).

Registration is observable: `EngineSettings` registers the new classes' settings, `WorldSim` imports new `EcsModule`s, and `ResourceLoader` adds new loaders, all through the `ClassDB` delegates. The loaded libraries stay mapped as long as the `ResourceLoader` caches their `Extension`, which outlives `ClassDB::clear()` in the teardown order ([overview.md](overview.md)).
