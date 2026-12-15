module;

#include <framework/reflection_macros.h>

#ifndef FEATHER_REFLECTION_PARSER
#include "math_defs.gen.h"
#endif

export module feather.math:math_defs;

import std.compat;
export import :precision;

export namespace feather {

using UByteColor = std::array<uint8_t, 4>;

// Plain integer vectors that only carry values (mesh indices, viewport extents).
// TODO: give them the operator set.
struct Vector2ui {
	uint32_t x = 0, y = 0;
};
struct Vector3ui {
	uint32_t x = 0, y = 0, z = 0;
};
struct Vector4ui {
	uint32_t x = 0, y = 0, z = 0, w = 0;
};

struct Vector2i {
	int32_t x = 0, y = 0;
};
struct Vector3i {
	int32_t x = 0, y = 0, z = 0;
};
struct Vector4i {
	int32_t x = 0, y = 0, z = 0, w = 0;
};

struct FEATHER_MATH_API Vertex {
	FSTRUCT(builtin);

	// Single precision whatever real_t is, as the GPU reads it; reflection goes through real_t accessors.
	[[get(get_position), set(set_position)]] Vector3f position;
	[[get(get_normal), set(set_normal)]] Vector3f normal;
	[[get(get_uv), set(set_uv)]] Vector2f uv;

	Vertex() = default;
	constexpr Vertex(Vector3 pos, Vector3 normal, Vector2 uv = Vector2::zero) : position(pos), normal(normal), uv(uv) {}
	constexpr Vertex(real_t px, real_t py, real_t pz, real_t nx, real_t ny, real_t nz, real_t u = 0, real_t v = 0)
			: position(px, py, pz)
			, normal(nx, ny, nz)
			, uv(u, v) {}
	Vertex(const Vertex&) = default;
	Vertex& operator=(const Vertex&) = default;
	Vertex(Vertex&&) = default;
	Vertex& operator=(Vertex&&) = default;

	bool operator==(const Vertex&) const;

	const Vector3& get_position() const { return position; }
	void set_position(const Vector3& value) { position = value; }
	const Vector3& get_normal() const { return normal; }
	void set_normal(const Vector3& value) { normal = value; }
	const Vector2& get_uv() const { return uv; }
	void set_uv(const Vector2& value) { uv = value; }
};

struct FEATHER_MATH_API AABB {
	Vector3 min;
	Vector3 max;

	AABB() = default;
	constexpr AABB(Vector3 min, Vector3 max) : min(min), max(max) {}
	constexpr AABB(real_t min_x, real_t min_y, real_t min_z, real_t max_x, real_t max_y, real_t max_z)
			: min(min_x, min_y, min_z)
			, max(max_x, max_y, max_z) {}
	AABB(const AABB&) = default;
	AABB& operator=(const AABB&) = default;
	AABB(AABB&&) = default;
	AABB& operator=(AABB&&) = default;

	bool operator==(const AABB&) const;

	[[nodiscard]] bool intersects(const AABB& other) const;
	[[nodiscard]] bool intersects(const Vector3& point) const;
};

// Helper Functions
FEATHER_MATH_API real_t deg_to_rad(real_t degrees);
FEATHER_MATH_API real_t rad_to_deg(real_t radians);

FEATHER_MATH_API Vector3 deg_to_rad(const Vector3& degrees);
FEATHER_MATH_API Vector3 rad_to_deg(const Vector3& radians);

// The smallest power of two that is at least x; 0 gives 1, and anything above 2^31 wraps to 0.
FEATHER_MATH_API uint32_t round_up_to_next_pow_2(uint32_t x);

template <class T>
	requires std::is_integral_v<T>
constexpr bool is_power_of_two(T x) {
	return x > 0 && (x & (x - 1)) == 0;
}

// The smallest multiple of `multiple` that is at least val; a multiple of 0 leaves val unchanged.
constexpr uint32_t raise_to_next_multiple_of(uint32_t val, uint32_t multiple) {
	return multiple == 0 ? val : (val + multiple - 1) / multiple * multiple;
}

FEATHER_MATH_API Matrix convert_direction_vector_to_rotation_matrix(Vector3 forward);

namespace math::matrices {

enum class Axis : uint8_t {
	X = 0,
	Y,
	Z
};

// Row `i` of the upper 3x3, which is axis `i` of the transform.
inline Vector3 get_axis(const Matrix& mat, Axis axis) {
	const Vector4& row = mat[std::to_underlying(axis)];
	return { row.x, row.y, row.z };
}

inline void set_axis(Matrix& m, uint32_t i, const Vector3& axis) {
	m[i] = { axis.x, axis.y, axis.z, m[i].w };
}

// Normalizes each of the three axes, keeping the rotation and dropping the scale.
inline void remove_scaling(Matrix& m) {
	for (uint32_t i = 0; i < 3; ++i) {
		const Vector3 axis = get_axis(m, static_cast<Axis>(i));
		const real_t length_squared = axis.length_squared();
		set_axis(m, i, length_squared > 0 ? axis / std::sqrt(length_squared) : axis);
	}
}

inline Vector3 get_origin(const Matrix& mat) {
	return mat.translation();
}

} //namespace math::matrices

inline constexpr float small_number = 1.e-4f;
inline constexpr float quaternion_normalize_threshhold = 0.01f;

} //namespace feather
