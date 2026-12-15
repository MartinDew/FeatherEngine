# math

`feather.math` provides the engine's float and double vector, quaternion, matrix and color types. It re-exports `feather.framework`. The types are plain structs whose layout mirrors RTM's storage types (`rtm_interop.cppm` holds `static_assert`-style checks through `mirrors_rtm_storage`). Every operator loads its operands into an RTM SIMD register, computes, and stores back, so the types stay trivially reflectable and copyable.

## Conventions

- Right-handed coordinates; +X right, **+Y up**, **-Z forward**.
- **Row vectors**: a vector is transformed as `v * M`. `Matrix` is stored as four rows: rows 0-2 are the basis axes and row 3 is the translation, the layout RTM and GPU uploads both use. A TRS matrix is scale, then rotate, then translate.
- **`a * b` applies `a` first, then `b`**, for matrices, quaternions and `Transform::multiply`.
- Projections are hand-written (RTM's own camera helpers are left-handed). Depth maps to **[0, 1]**. `Projection::create_reverse_z()` returns a reverse-Z copy that swaps near and far.
- View matrices are the inverse of the camera transform, looking down -Z.

## Types

| Header | Types |
| --- | --- |
| `vector2/3/4.cppm`, `quaternion.cppm`, `matrix.cppm`, `color.cppm` | `Vector2f/d`, `Vector3f/d`, `Vector4f/d`, `Quaternionf/d`, `Matrix4x4f/d`, `Colorf`. |
| `precision.cppm` | Chooses the unsuffixed names. `real_t`, `Vector2`, `Vector3`, `Vector4`, `Quaternion` and `Matrix` are float by default and double when `FEATHER_DOUBLE_PRECISION` is defined (xmake option `double_precision`). `Color` is always `Colorf`. |
| `transform.cppm` | `Transform` (`position`, `rotation`, `scale`) with relative-transform and multiply helpers; construction from a `Matrix`. |
| `projection.cppm` | `Projection`, `ProjectionType`: perspective and orthographic, symmetric and off-center, optional reverse-Z. Parameters are stored as floats. |
| `mesh_data.cppm` | `MeshData` and `Index`: CPU-side mesh data used by resources and renderers. |
| `math_defs.cppm` | Shared constants and helpers, and `Vertex`. |

## Reflection

Math types are declared `FSTRUCT(builtin)` (for example `FSTRUCT(builtin(Vector3))`, which describes `Vector3f` under the alias `Vector3` in a single-precision build). A builtin gets an `FType` but is **not** registered in `ClassDB`: `Variant` stores them inline (`VECTOR3`, `TRANSFORM`, and so on) and reflection builds their `ClassInfo` on demand through `Variant::get_builtin_class_info`. The math module sits below reflection, so it is built with `feather.external_bind`, and reflection binds its enums (for example `ProjectionType`) through `feather.bind_dirs`. In the ECS, builtins are registered as components explicitly by `MathWorldModule` (see [world.md](world.md)).
