# Reflection

Reflection lets code look at a class by name at runtime: its properties, methods, parent and lifecycle. The engine uses it to find renderers and loaders, to register settings, to turn types into ECS components, and to let project libraries add classes without the engine knowing about them in advance.

Reflection is opt-in. You annotate a class, a Python generator reads the headers at build time and emits descriptors, and registration turns them into a `ClassInfo` in the `ClassDB`.

## Declaring a class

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

`FCLASS` marks a class with a vtable that derives from `Reflected`. `FSTRUCT` marks plain data, and `FENUM()` goes on the line before an `enum class`. For each module the generator also writes `register_<module>_types()`, which registers the module's classes, parents first.

### Properties and methods

Only annotated members are reflected.

| Attribute | Meaning |
| --- | --- |
| `[[get]]`, `[[set]]` | Expose the member as a property that reads or writes the field. |
| `[[get(access)]]`, `[[set(access)]]` | `public`, `protected` or `private`: the reflected access of that side, independent of C++ access. |
| `[[get(fn)]]`, `[[set(fn)]]` | Go through a named function instead of the field. |
| `[[name(foo)]]` | Rename the property. By default it is the member name without a leading underscore. |
| `[[method]]`, `[[method(name)]]` | Bind a method, optionally under another name. Static methods and trailing default arguments work. |

### Modifiers

Modifiers go in `FCLASS(...)` or `FSTRUCT(...)`.

| Modifier | Effect |
| --- | --- |
| `abstract` | Forces the abstract flag. Abstract and non-default-constructible types are also detected from the type. |
| `novtable` | A value type that does not derive from `Reflected`. `FSTRUCT` implies it. |
| `builtin`, `builtin(Alias)` | A type `Variant` stores natively. It gets a descriptor but no `ClassDB` entry. |
| `EcsModule` | Generates the hook the world calls to import the module. |
| `no_component` | A value type that is never registered as an ECS component. |
| `embeddable` | A resource class whose properties describe an instance completely, so a [scene file](resources.md#scene-files) can hold one that has no file of its own. |

More modifiers can be loaded with `--extension scope=path`; they are Python classes registered through `tools/codegen/modifier_api.py`.

## ClassDB

`ClassDB` is the registry of every `ClassInfo`, keyed by name. It can look a class up, list the children of a class, create an object of a creatable class, and return a public static method as a `Callable`.

It also publishes events: `on_class_registered` and `on_subclass_registered(base, ...)` fire for every class registered later, including ones from project libraries. This is how the engine discovers settings, resource loaders and ECS modules.  A subscriber only sees registrations that happen after it attaches, so the order of startup matters (see the [overview](overview.md)).

A class can also declare `[[method]] static void _register_settings()`. The settings registry calls it when the class registers ([Core](core.md)).

## Reference counting

`RefCounted` is the base for objects that are freed when their last owner lets go, and `Ref<T>` is the owning pointer to one. The count starts at 0 and only a `Ref` raises it, so an object that is never wrapped in a `Ref`, such as a stack instance, is never deleted. `try_reference()` raises the count only while it is above 0, which lets a non-owning lookup (a cache) tell whether an object is already being destroyed. Reference cycles leak.

A subclass can override two hooks that run while the whole object exists, unlike its constructor and destructor: `_post_create()` runs on the first reference, and `_before_destroy()` after the last one is dropped, just before the object is deleted. Neither runs for an object that is never wrapped in a `Ref`.

A `Variant` holds an object through an `ObjectHandle`. The handle owns a reference only when the object already had one when the handle was made. A handle on any other object, `RefCounted` or not, is a plain pointer and never touches the object, so it can't free it. Reading such an object back as a `Ref<T>` fails, since a new `Ref` would delete it when it died. A handle made before the first `Ref` exists stays non-owning for good, so it dangles if that `Ref` is later dropped. `Ref(T*)` takes the object to be alive, so a lookup that may race with destruction uses `try_reference()` and `Ref::adopt` instead.

## Variant and Callable

`Variant` is the one value type that properties, method arguments and scripts exchange. It holds `nil`, bool, int, float, the math types, `RID`, `String`, arrays, paths, byte arrays, an object, a reflected value type or a `Callable`. Objects are held by pointer. Value types and the rest are held by value, and reading a property copies it out, so a `Variant` never points into storage owned by something else. `get`, `set` and `call` walk the class chain from the most derived class and enforce the reflected access level.

`Callable` is a function value that can live in a `Variant`. It wraps a function and marshals its arguments to and from `Variant`. Copies share state, and missing trailing arguments are filled from the defaults. `VariantArray` is a copy-on-write array of `Variant`.
