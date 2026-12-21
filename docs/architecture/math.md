# Math

The math module provides vectors, quaternions, matrices, colors, `Transform` and `Projection`, in float and double flavors. They are plain structs laid out like RTM's storage types. Each operator loads its operands into an RTM register, computes and stores back, so the types stay trivially copyable and can be reflected.

`Vector3`, `Quaternion`, `Matrix` and `real_t` are aliases for the float types, or the double ones when the `double_precision` option is on. `Color` is always float.

## Conventions

- Right-handed, with +X right, **+Y up** and **-Z forward**.
- Vectors are rows: `v * M` transforms `v`. A matrix stores its three basis axes in rows 0 to 2 and the translation in row 3, the layout GPU uploads expect.
- `a * b` applies `a` first, then `b`, for matrices, quaternions and `Transform::multiply`. A TRS matrix is scale, then rotate, then translate.
- Projections are written by hand because RTM's camera helpers are left-handed. Depth maps to [0, 1], and `Projection::create_reverse_z()` returns a reverse-Z copy.
- A view matrix is the inverse of the camera's transform.

## Reflection

Math types are declared `FSTRUCT(builtin)`. A builtin has a descriptor but is not registered in `ClassDB`: `Variant` stores it inline and builds its `ClassInfo` on demand. The ECS registers the ones it needs as components explicitly (see [World](world.md)).
