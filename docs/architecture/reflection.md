# reflection

`feather.reflection` is the runtime type system. It re-exports `feather.math`. Reflection is opt-in: a class is described by a small amount of source annotation, a Python generator ([build.md](../build.md)) emits the compile-time descriptors, and the runtime turns them into `ClassInfo` entries in `ClassDB`.

## Pieces

- **`Reflected`**: base class of reflected objects (virtual `get_class_name`, `is_of_type`, `get_class_info`). `object_cast<T>` casts by class name.
- **`ClassInfo`**: the runtime description of one type: `name`, `cpp_name` (the compiler's spelling, which matches the identity flecs derives), `module_name`, `parent`/`parent_info`, `children`, `modifiers`, flags (`is_abstract`, `is_singleton`, `is_value_type`), `variant_type`, `size`/`alignment`/`is_empty`, `LifecycleHooks`, `properties` and `methods`. `ClassInfo::create_from_type<T>()` builds it from `FType<T>`. A `Property` has a getter and setter thunk with independent `AccessLevel`s; a `Method` has an `invoke` thunk, `param_count`, `is_static`, `access` and `default_args`.
- **`LifecycleHooks`**: type-erased default construct, destruct, copy, move and their `*_construct` forms over runs of `count` instances, plus `equals`. A null hook that is not marked illegal means the operation is trivial. They mirror flecs's lifecycle-trait rules so storage treats a type the way flecs' C++ API would.
- **`ClassDB`**: the singleton registry, keyed by `StaticString`.
  - `register_class<T>()` stores a `ClassInfo` (nodes never move, so `ClassInfo*` stays valid), links it to its parent (which must already be registered) and fires the delegates.
  - Lookup: `get_class_info`, `get_class_names`, `get_children_names`, `has_parent`, `get_enum`.
  - Creation: `instantiate(name)` and `create_object<T>(name)` for classes that are creatable; abstract, singleton and value types are not created through reflection.
  - Static methods: `get_static_method(class, name)` returns a public static method as a `Callable`.
  - Events: `on_class_registered(cb)` and `on_subclass_registered(base, cb)` fire for every later registration, including classes from extensions. This is how loaders, settings and ECS modules are discovered.
  - `ClassDB::clear()` empties the registry; it must run before extension libraries unmap ([overview.md](overview.md)).
- **`Variant`**: a tagged value that is the common currency for properties, method arguments and scripts. `VariantType`: `NIL`, `BOOL`, `INT`, `FLOAT`, the math types, `RID`, `STRING`, `ARRAY`, `PATH`, `BYTE_ARRAY`, `OBJECT`, `VALUE`, `CALLABLE`. Objects are held by `Reflected*` (never copied in), reflected value types in a heap `ValueBox` managed through their lifecycle hooks, and math types and `String` inline. Access goes through one path for every kind: `get_instance()` returns the held `(void*, ClassInfo*)`, and `get`, `set`, `call` walk the class chain from the most derived class, enforcing `AccessLevel` (the `*_internal` entry points skip the check). `as<T>()` returns `std::expected`. `Variant::evaluate` applies a `VariantOperator` through a compile-time dispatch table.
- **`Callable`**: a function value usable as a `Variant` (`VariantType::CALLABLE`). It wraps a `std::function<Variant(std::span<Variant>)>` plus a parameter count and optional default arguments; construct it from a function pointer or `std::function` and the template machinery in `callable_templates.cppm` marshals arguments to and from `Variant`. Copies share state, so a copy compares equal to its source. `call(args...)` pads missing trailing arguments from the defaults. Function-type code is kept out of line in `callable.cpp` for GCC module compatibility.
- **`VariantArray`**: a copy-on-write array of `Variant` (`ARRAY`). A `CowVector<T>` or contiguous container converts to and from it element-wise.

## Declaring a reflected class

```cpp
module;
#include <framework/reflection_macros.h>
#ifndef FEATHER_REFLECTION_PARSER
#include "player.gen.h"            // must be the last include
#endif

export module feather.game:player;

import std;
import feather.reflection;

export namespace feather {

class Player : public Reflected {
	FCLASS();

	[[get, set]] int32_t health = 100;                  // property "health"
	[[name(speed), get(public), set(protected)]] float _speed = 3.0f;
	[[get(public)]] String _label;                      // read-only

public:
	[[method]] void heal(int32_t amount, bool overheal = false);
};

} // namespace feather
```

The generator reads headers containing `FCLASS`/`FSTRUCT`/`FENUM`, so a header like the one above yields `player.gen.h` (the `GEN_BODY` expansion for `FCLASS`) and a `register_<module>_types` function that registers every class in the module, parents first. Enums are tagged `FENUM()` on the line before `enum class`. A plain data type with no vtable is declared `FSTRUCT()` (or `FCLASS(novtable)`); in a world it becomes an ECS component.

## Attributes

Parsing is syntactic and opt-in: only annotated members are inspected.

| Attribute | Meaning |
| --- | --- |
| `[[get]]`, `[[set]]` | Reflect the member as a property with a public accessor. Bare, the property reads or writes the field directly. |
| `[[get(access)]]`, `[[set(access)]]` | `public`, `protected` or `private`: the reflected accessibility of that side, independent of C++ access. |
| `[[get(fn)]]`, `[[set(fn)]]` | Route through a named accessor function instead of the field. |
| `[[name(foo)]]` | Override the property name (default: the member name minus a leading underscore). A bare `[[name]]` implies both accessors. |
| `[[method]]` | Bind the method. Static methods and trailing default arguments are supported; the defaults become `Method::default_args`. |
| `[[method(name)]]` | Bind under a different name, for example to expose an overload as one reflected name. |

Members inside `#if` blocks are reflected under the same condition.

## Modifiers

Modifiers go in `FCLASS(...)`/`FSTRUCT(...)`:

| Modifier | Effect |
| --- | --- |
| `singleton` | Adds the `FDECLARE_SINGLETON` boilerplate; the class is not creatable through reflection. |
| `abstract` | Forces the abstract flag (abstract and non-default-constructible types are also detected from `T`). |
| `novtable` | A value type that is not derived from `Reflected` (implied by `FSTRUCT`). |
| `builtin` / `builtin(Alias)` | A type `Variant` stores natively (math, `String`): it gets an `FType` but no `ClassDB` registration. |
| `EcsModule` | Generates the static `_import_module(WorldSim*)` hook that `WorldSim` calls ([world.md](world.md)). |
| `no_component` | A value type that is never registered as an ECS component. |

Further modifiers can be loaded with `--extension scope=path`; they are Python classes registered through `tools/codegen/modifier_api.py`.

## Settings hook

A reflected class may declare `[[method]] static void _register_settings()`. `EngineSettings` calls it when the class registers; see [core.md](core.md).
