export module feather.reflection:variant_type;

import std.compat;
import feather.framework;
import :variant_array;
import :reflected;
import :reflection_utils;
import feather.math;

export namespace feather {

class Variant;
class Callable;

enum class VariantType : uint8_t {
	NIL = 0,
	BOOL,
	// Math
	INT,
	FLOAT,
	VECTOR3,
	VECTOR2,
	VERTEX,
	COLOR,
	VECTOR4,
	QUATERNION,
	MATRIX,
	TRANSFORM,
	// Misc
	RID,
	STRING,
	ARRAY,
	PATH,
	BYTE_ARRAY,
	// Objects
	OBJECT,
	// A reflected value type owned by the Variant
	VALUE,
	CALLABLE,
	// Invalid
	INVALID
};

#define VARIANT_TYPE_OPTION(class_name, variant_name)                                                                  \
	else if constexpr (std::is_same_v<T, class_name>) {                                                                \
		return VariantType::variant_name;                                                                              \
	}

// Helper to get VariantType enum from C++ type
template <class T>
consteval VariantType get_variant_type() {
	if constexpr (std::is_same_v<T, bool>) {
		return VariantType::BOOL;
	}
	else if constexpr ((std::is_integral_v<T> && !std::is_same_v<T, bool>) || std::is_enum_v<T>) {
		return VariantType::INT;
	}
	else if constexpr (std::is_floating_point_v<T>) {
		return VariantType::FLOAT;
	}
	else if constexpr (std::is_same_v<Vector3, T>) {
		return VariantType::VECTOR3;
	}
	else if constexpr (std::is_same_v<Vector2, T>) {
		return VariantType::VECTOR2;
	}
	else if constexpr (std::is_same_v<Color, T>) {
		return VariantType::COLOR;
	}
	else if constexpr (std::is_same_v<Vertex, T>) {
		return VariantType::VERTEX;
	}
	else if constexpr (std::is_same_v<Vector4, T>) {
		return VariantType::VECTOR4;
	}
	else if constexpr (std::is_same_v<Quaternion, T>) {
		return VariantType::QUATERNION;
	}
	else if constexpr (std::is_same_v<Matrix, T>) {
		return VariantType::MATRIX;
	}
	else if constexpr (std::is_same_v<Transform, T>) {
		return VariantType::TRANSFORM;
	}
	else if constexpr (std::is_same_v<T, std::string> || std::is_same_v<T, std::string_view>) {
		return VariantType::STRING;
	}
	else if constexpr (std::is_same_v<T, VariantArray> || std::is_array_v<T> || is_contiguous_container<T>) {
		return VariantType::ARRAY;
	}
	VARIANT_TYPE_OPTION(RID, RID)
	VARIANT_TYPE_OPTION(Path, PATH)
	VARIANT_TYPE_OPTION(ByteArray, BYTE_ARRAY)
	VARIANT_TYPE_OPTION(Callable, CALLABLE)
	// object
	else if constexpr (
			(std::is_pointer_v<T> && std::is_base_of_v<Reflected, std::remove_pointer_t<T>>) ||
			std::is_base_of_v<Reflected, T>
	) {
		return VariantType::OBJECT;
	}
	else if constexpr (is_reflected_value_type<T>) {
		return VariantType::VALUE;
	}
	// Void case
	else if constexpr (std::is_same_v<T, std::nullptr_t> || std::is_void_v<T>) {
		return VariantType::NIL;
	}
	// Default case
	else {
		return VariantType::INVALID;
	}
}

// A type Variant can hold, or Variant itself, which a bound method takes or returns as is.
template <typename T>
concept VariantCompatible = std::is_same_v<T, Variant> || get_variant_type<T>() != VariantType::INVALID;

} // namespace feather

namespace feather {

// Checked where a Callable or bound method is built, by which point Variant is complete.
template <class R, class... A>
concept VariantBindable =
		(std::is_void_v<R> || std::is_constructible_v<Variant, R>) && (VariantCompatible<std::decay_t<A>> && ...);

} // namespace feather
