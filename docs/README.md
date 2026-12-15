# FeatherEngine documentation

- [Architecture overview](architecture/overview.md): the layer chain, startup and teardown order, and the per-frame flow between the game and render threads.
- [framework](architecture/framework.md): the base layer: `StaticString`, `String`, `CowVector`, `Delegate`, reflection descriptors, the global allocator.
- [math](architecture/math.md): vector, quaternion, matrix and color types on RTM, plus the coordinate conventions.
- [reflection](architecture/reflection.md): `ClassInfo`, `ClassDB`, `Variant`, `Callable`, `VariantArray` and the codegen attributes and modifiers.
- [core](architecture/core.md): the settings registry, `LaunchSettings`, `ProjectSettings`, `FileSystem`, `JobScheduler`, the engine and window.
- [resources](architecture/resources.md): `ResourceLoader`, format loaders and the project extension ABI.
- [rendering](architecture/rendering.md): `Renderer`, `NullRenderer`, `RenderingServer` and the double-buffered `RenderScene`.
- [world](architecture/world.md): the reflected flecs `World`, component registration, `EntityHandle`, `WorldSim` and `EcsModule`s.
- [Build system](build.md): xmake options, `link_mode`, the `feather.module` rule, codegen, the global allocator, cross-compiling and CI.
- [Testing](testing.md): running the suite, the runner and `test_types` layout, death tests, writing a new test.
