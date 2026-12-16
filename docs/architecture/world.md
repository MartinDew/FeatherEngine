# World

The world module is the engine's ECS. It builds on [flecs](https://github.com/SanderMertens/flecs) and layers reflection over it: the engine's types become components, entities can be handled by scripts and other binaries by name, and project extensions add their own components and systems without the engine knowing them in advance.

## World

`World` is the engine's view of an ECS world. Its job is to register reflected value types as flecs components. A value type qualifies when it is creatable, not abstract and not a singleton, and is not marked `no_component`. The component carries the type's size, alignment and lifecycle from its `ClassInfo`. An empty type becomes a tag.

The component's flecs name comes from the C++ type, so typed code in any binary, for example `entity.get<Light>()`, finds the same component the reflected path registered, before or after registration.

Engine code uses the `Entity` alias and `EcsTimer` instead of the raw flecs types.

## EntityHandle

`EntityHandle` is the reflected way to reach an entity: create, destroy, name, parent, children, add and remove components, and read or write a component as a `Variant`. Data is copied in and out, so a `Variant` never points into ECS storage. A handle is valid only as long as its world.

## WorldSim

`WorldSim` owns the world and drives it. It runs the fixed-rate and per-frame updates, and manages scenes. A scene is an entity, and a query can be limited to the active one, which is how only the active scene is rendered.

### Initialization order

`WorldSim::init` runs after the project's extensions are loaded and does these steps in order:

1. Register every value type in `ClassDB` as a component, so modules can use them by type as soon as they import.
2. Subscribe to `ClassDB` so value types registered later are registered too.
3. Create the first scene and make it active.
4. Subscribe to new `EcsModule` classes, then import the ones already registered.

The subscription in step 4 fires immediately on every registration. It must come after step 3, otherwise a module from a project library would import into a world that has no scene yet.

## EcsModule

An `EcsModule` is a reflected class that installs components and systems into a world. Declaring `FCLASS(EcsModule)` makes the generator add the import hook, and the module's constructor does the work. The engine ships three:

- the core module, for scenes;
- the math module, which registers the built-in math types as components;
- the rendering module, whose systems fill the `RenderScene` and commit it each frame.

A project extension registers its own `EcsModule` in `ClassDB` and the world imports it.
