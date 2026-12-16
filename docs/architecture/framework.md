# framework

`feather.framework` is the bottom layer. It has no engine dependencies, and every other module imports it (math re-exports it, so the whole chain does). Headers `framework/reflection_macros.h` (`FCLASS`, `FSTRUCT`, `FENUM`, `FMODULE_NAME`) and `framework/singleton_helpers.h` are included everywhere. Its interface is `framework/framework.cppm`, which re-exports every partition.

## Contents

| Partition | What it provides |
| --- | --- |
| `static_string` | `StaticString`: a constexpr string with a crc32 hash, built with the `_ss` literal. It is the key type for class, property, method and setting-adjacent lookups throughout the engine. |
| `string` | `String`: a UTF-8 by convention byte string on a copy-on-write buffer. Copies share characters and a write clones only while shared. It is the type a `Variant` holds for `STRING`, and engine-owned text (settings, names, error messages) uses it too. |
| `cow_vector` | `CowVector<T>`: copy-on-write vector with reference-counted buffers, so copies are O(1). `push_back`, `emplace_back` and `resize` accept a reference to one of the vector's own elements, because growth builds the new elements before freeing the old buffer. `ByteArray` (in `bytes`) is `CowVector<Byte>`. |
| `delegate` | `Delegate<Args...>`: multicast callback list; `subscribe` returns an id used by `remove`. `ClassDB` registration events use it. |
| `static_indexed_array` | `StaticIndexedArray<T>`: elements keep their index for their lifetime; backs `Delegate`. |
| `ftype` | Compile-time reflection descriptors: `FType<T>`, `PropertyDesc`, `MethodDesc`, `AccessLevel`. See below. |
| `functions`, `container_utils` | `bind_method`, `Visitor`, `swap_remove`, container concepts. |
| `rid`, `path`, `spinlock`, `assert` | `RID`, `Path` (alias of `std::filesystem::path`), `spinlock`, and `fassert`. |

`fassert(condition, message)` is the engine's assertion; the singleton helpers and registry code use it for invariants.

## Reflection descriptors

The codegen ([reflection.md](reflection.md)) emits an `FType<T>` specialization for each reflected type. It records `name`, `parent`, `module_name` (from `FMODULE_NAME`), the modifier names, and tuples of `PropertyDesc<getter, setter>` and `MethodDesc<&T::method>` entries. A method descriptor can carry a `defaults` function returning the values of its last N parameters. `ClassInfo::create_from_type<T>()` in reflection consumes these; framework itself only declares them, which is why types in framework and math are described here but registered by reflection (the `feather.external_bind` / `feather.bind_dirs` options in [build.md](../build.md)).

`AccessLevel` (`Public`, `Protected`, `Private`) mirrors C++ access and gates script and editor access through `Variant::get`, `set` and `call`.

## Singletons

`FDECLARE_SINGLETON(T)` declares a static `_instance` and `get()`; `FSINGLETON_INSTANCE(T)` defines them with an assertion that the instance exists, and `FSINGLETON_CONSTRUCT_INSTANCE()` claims the slot in the constructor. `get()` lives in the owning module so dependents call an exported function instead of reading `_instance`. The same pattern is what `FCLASS(singleton)` generates. A singleton is constructed explicitly (by `Main`, `DefaultEngine`, or a test) and is never created through reflection.

## Global allocator

`alloc_overrides.cpp` replaces every global `operator new` and `operator delete` (sized, aligned, nothrow, array) with calls to `feather_alloc` / `feather_free` (and the aligned variants) from `alloc.h`. Their only implementation is `alloc.cpp`, exported from the framework module. Every allocation in the engine and in every project DLL therefore comes from one heap, which keeps ownership transferable across the DLL boundary on Windows, where each binary otherwise has its own CRT heap. The override file must be compiled into each binary exactly once; the build rules arrange this (see [build.md](../build.md)).
