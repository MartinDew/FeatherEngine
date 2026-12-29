# Framework

The framework module is the bottom layer. It depends on nothing else in the engine and every other module imports it.

## Containers and strings

- `StaticString` is a constexpr string with a precomputed hash, written with the `_ss` literal. It is the key for class, property and method lookups.
- `String` is a byte string on a copy-on-write buffer. Copies share their characters and a write clones only while the buffer is shared.
- `CowVector<T>` is a copy-on-write vector. Copying one costs nothing, which is why a whole `RenderScene` can be handed to the render thread by value. Reads never clone; writes go through `set`, `data_w` and `span_w`, which clone a shared buffer first.
- `Delegate<Args...>` is a multicast callback list. `ClassDB` uses it to announce registrations.

## Singletons

Engine services are singletons constructed explicitly by `Main`, `DefaultEngine` or a test, never through reflection. A singleton inherits `Singleton<T>`, whose constructor records the instance and whose `get()` asserts it exists. `ClassDB` marks any class with a `Singleton<T>` base as a singleton and adds the `singleton` modifier to its `ClassInfo`.

## Reflection descriptors

The code generator emits an `FType<T>` for every reflected type: its name, parent, module, properties and methods, all as compile-time data. The framework only declares the descriptors. `ClassDB` in the reflection layer turns them into runtime `ClassInfo` objects. See [Reflection](reflection.md).

## Global allocator

Every `new` and `delete` in the engine and in every project library goes to one heap, owned by the executable. On Windows each binary otherwise gets its own CRT heap, and an object allocated in a project library could not be freed by the engine. The override file is compiled into each binary exactly once; the [build](../build.md) rules take care of that.
