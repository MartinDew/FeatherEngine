# Framework

The framework module is the bottom layer. It depends on nothing else in the engine and every other module imports it.

## Containers and strings

- `StaticString` is a constexpr string with a precomputed hash, written with the `_ss` literal. It is the key for class, property and method lookups.
- `String` is a byte string on a copy-on-write buffer. Copies share their characters and a write clones only while the buffer is shared.
- `CowVector<T>` is a copy-on-write vector. Copying one costs nothing, which is why a whole `RenderScene` can be handed to the render thread by value.
- `Delegate<Args...>` is a multicast callback list. `ClassDB` uses it to announce registrations.

## Singletons

Engine services are singletons constructed explicitly by `Main`, `DefaultEngine` or a test, never through reflection. `FDECLARE_SINGLETON` adds the instance slot, a `SingletonGuard` member that fills it for the object's lifetime, and `get()`, which asserts the instance exists. `FCLASS(singleton)` adds the same and the generated register file defines `_instance` and `get()`; a class outside reflection defines them with `FSINGLETON_INSTANCE`. `get()` is defined in the owning module so that dependents call a function instead of reading a variable across a module boundary.

## Reflection descriptors

The code generator emits an `FType<T>` for every reflected type: its name, parent, module, properties and methods, all as compile-time data. The framework only declares the descriptors. `ClassDB` in the reflection layer turns them into runtime `ClassInfo` objects. See [Reflection](reflection.md).

## Global allocator

Every `new` and `delete` in the engine and in every project library goes to one heap, owned by the executable. On Windows each binary otherwise gets its own CRT heap, and an object allocated in a project library could not be freed by the engine. The override file is compiled into each binary exactly once; the [build](../build.md) rules take care of that.
