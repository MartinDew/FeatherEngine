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

`ResourceLoader::load` takes a path or a `RID`. A `RID` is known once `index_project()` has run or its file has been loaded; a resource made in code is found only while something holds it. The loader finds the format loader for a file by its extension. A resource is loaded the first time it is requested, and later requests return the same one without running the format loader again, for as long as something references it. Once nothing does, it is freed, and the next request reads it from disk again. When the project starts, `index_project()` walks `res://`, gives every resource file its RID, and loads the files whose loader asks for immediate loading, which is how extensions get in before anything else runs; the loader keeps those alive for the whole run. Files are told apart by their path from `FileSystem::to_engine_path`, so every spelling of a file finds the same resource.

Loaders are reflected classes derived from `ResourceFormatLoader`. The loader creates one of each as it is registered, so adding a loader, from the engine or from a project library, is just registering the class.

## Scene files

A scene is saved as JSON in a `.fscene` file and loaded as a `SceneResource`, which holds the file's contents as plain records. Loading one does not touch the ECS world; [`WorldSim`](world.md#scene-files) creates the entities.

```json
{
	"version": 1,
	"name": "Level1",
	"resources": [
		{ "class": "BoxMesh" },
		{ "class": "PBRMaterial", "properties": { "metallic_factor": 0.5 } }
	],
	"entities": [
		{
			"name": "Box1",
			"components": {
				"MaterialInstance": { "material": { "embedded": 1 } },
				"MeshInstance": { "mesh": { "rid": 81234, "path": "res://meshes/box.obj" } },
				"Transform": { "position": [0.0, -1.0, -3.0] }
			},
			"children": [{ "name": "Handle" }]
		},
		{
			"name": "Lamp1",
			"scene": { "rid": 99812, "path": "res://scenes/lamp.fscene" },
			"components": { "Transform": { "position": [2.0, 0.0, 0.0] } }
		}
	]
}
```

| Field | Contents |
| --- | --- |
| `name`, `components` | The scene entity's own name and components. |
| `entities`, `children` | Entities in name order. Names are unique among siblings; an entity can have none. |
| `components` | The properties that differ from a new component. A tag is `{}`. |
| `scene` | The entity is an instance of another scene. Its `components` hold the differences from that scene's root. |
| `resources` | Resources that have no file of their own. |

Vectors, colors, quaternions and matrices are arrays of numbers, and enums are written by name. Inside an array property, where nothing else says what an element is, such a value carries its type: `{ "type": "Vector3", "value": [0.0, 1.0, 0.0] }`.

A property that refers to a resource is written in one of two ways:

- **With a file:** `rid` and `path`. The RID is what counts, so the reference survives moving the file. The path is used, with a warning, only when no file has the RID, for example because its `.import` was deleted.
- **Made in code:** `embedded`, an index into `resources`. Entities that share a resource still share it after loading. The class must have the `embeddable` [modifier](reflection.md#modifiers), as `BoxMesh` and `PBRMaterial` do.

Any other resource is an error when saving. This covers a `ComplexMesh` built in code and a file outside the project. Loading skips what it can't use and prints a message for each:

- A component or property that the engine doesn't have, because an extension is missing or a name changed.
- A property whose value has the wrong type. It keeps its default.
- A resource whose file is missing. The property is left empty.

Saving the scene again over its file then loses these. An instance of a missing scene is the exception: it stays in the scene without children, and keeps its reference and its changes.

`JsonSerializer` does the conversion. It also converts a single `Variant` to and from JSON.

## Project extensions

A project can ship a shared library that adds classes to the running engine: renderers, loaders, ECS modules and components. The library exports one C function:

```cpp
extern "C" Extension* _load_extension();    // allocate and return the Extension
```

A library without `_load_extension` is not a Feather extension and is ignored. The `Extension` names an entry point that the engine calls, and the entry point registers the library's classes with `ClassDB`.

Everything else follows from that registration. The settings registry, the world and the resource loader are subscribed to `ClassDB`, so the new classes' settings are registered, their ECS modules imported and their loaders created.

The library only creates the `Extension`; the engine deletes it when the last reference goes. With the [global allocator](framework.md#global-allocator) the library and the engine share one heap, so that is safe across binaries. The `Extension`'s destructor is the engine's, and the library is unmapped only after it has run. The loader keeps the library mapped until after `ClassDB` is cleared at shutdown ([Overview](overview.md#shutdown)).
