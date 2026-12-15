# world

`feather.world` exposes flecs through reflection. It re-exports `feather.rendering`. flecs is not hidden: typed flecs code works in the engine, while reflection lets scripts and other binaries reach the same data by name.

## World

`World` inherits `Reflected` first (codegen takes the first base as the reflected parent) and `flecs::world`. A copy, or a `World` built from any `flecs::world` handle, views the same refcounted world. It adds reflection-driven registration:

- `register_component(const ClassInfo&)` / `register_component(StaticString)` turn a reflected **value type** into a flecs component. The entity is created at `feather.<module>.<class>` (the module is the `FMODULE_NAME` of the declaring module), with the C++ type's flecs symbol, so typed use (`entity.get<Light>()`) in any binary resolves to the same component, before or after registration. Size, alignment and lifecycle hooks come from `ClassInfo`; an empty type becomes a tag. The component entity gets a `ReflectedComponent { const ClassInfo* info }` so the world can find the `ClassInfo` again.
- A type qualifies when it is a value type, creatable, not abstract, not a singleton and not marked `no_component`. `register_reflected_components()` registers every qualifying class already in `ClassDB`.
- `register_builtin_component<T>()` registers a type `Variant` stores natively (`Transform`, `Vector3`, ...) under its `FType` name and links it to its built-in `ClassInfo`.
- `import<T>()` wraps flecs' import and moves a reflected module's entity to `feather.<module>.<class>`.
- `create_entity`, `get_entity` and `get_component(class_name)` are reflected methods returning `EntityHandle`.

Because the name a type has in flecs comes from the compiler's spelling, `ClassInfo::cpp_name` is computed the same way; `WorldSim::init` asserts that the two agree for `Scene`.

The `Entity` alias (`using Entity = flecs::entity;`, in `ecs_defs.cppm`) and `EcsTimer` are the names engine code uses instead of the raw flecs types.

## EntityHandle

`EntityHandle` is a reflected `FSTRUCT(no_component)`: a plain `(ecs_world_t*, id)` pair, valid only while its world is. It converts to and from `Entity`. Reflected methods: `is_valid`, `destroy`, `get_name`/`set_name`, `get_parent`/`set_parent`, `get_children`, `add`/`remove`/`has` (by component entity) and `get_component`/`set_component`, which copy data in and out as a `Variant`, so a Variant never points into ECS storage.

## WorldSim

`WorldSim` is a singleton `Simulation` (`init`, `fixed_update`, `update`) that owns the `World` (`get_world()` is a reflected method), the active scene and the `fixed_tick` timer (period `Engine::simulation_time`) systems can use through `execute_fixed`. Scenes are entities with a `Scene` component; `create_scene`, `set_active_scene` and `add_to_scene` manage them, and `scene_query<...>()` builds a query scoped to the active scene (`ActiveScene` tag). `update` calls flecs `progress()`.

### `WorldSim::init` order

1. Check that `ClassInfo` and flecs agree on the name of `Scene`.
2. `register_reflected_components()`: every value type in `ClassDB` becomes a component, before any module imports and uses them by type.
3. Subscribe to `ClassDB::on_class_registered` so later value types (from project DLLs) are registered as they appear.
4. Create the first scene and make it active.
5. Subscribe to `ClassDB::on_subclass_registered("EcsModule")`, calling each new class's static `_import_module`.
6. Import every `EcsModule` subclass already registered, by looking up `_import_module` in `ClassDB` and calling it.

Step 5 must follow step 4 and `init()` must follow `index_project()`: the subscription fires immediately on every registration, so subscribing from the constructor would let a DLL's module import into a world that does not exist yet. Running after `index_project()` is also what lets step 6 pick up modules from project DLLs.

## EcsModule

An `EcsModule` is a reflected class that installs components and systems into a world. Declaring `FCLASS(EcsModule)` makes codegen add the static `_import_module(WorldSim*)`, which calls `sim->get_world()->import<T>()`; the module's constructor taking a `World` does the work. Engine modules:

- `CoreWorldModule`: defines no systems; `Scene`, `ActiveScene` and `InScene` are value types and are registered as components by `WorldSim`.
- `MathWorldModule`: registers `Transform`, `Vector3`, `Matrix` and `Color` as builtin components. Modules whose systems use them import it first.
- `RenderingWorldModule`: defines `MeshInstance` and `MaterialInstance` components and four systems that feed `RenderingServer`: `Begin Render Scene`, `Fill Render Scene` and `Fill lights` in the PreStore phase (`.with<ActiveScene>().up()`, so only the active scene's entities are submitted) and `Commit Render Scene` in OnStore.

A project extension adds its own `EcsModule` and components by registering them in `ClassDB`; the delegates above wire them up.
