export module feather.framework:bytes;

import std;
import :cow_vector;

export {
using Byte = std::byte;

// One entry point so an array never also decays into the pointer form. A pointer has no known extent when null,
// so only the pointer form yields a dynamic-extent span.
template <class T>
auto to_bytes(T&& obj) {
	using Value = std::remove_reference_t<T>;
	if constexpr (std::is_pointer_v<std::remove_cv_t<Value>>) {
		using Pointee = std::remove_pointer_t<std::remove_cv_t<Value>>;
		static_assert(std::is_trivially_copyable_v<Pointee>, "Type must be trivially copyable for Byte conversion");
		using Element = std::conditional_t<std::is_const_v<Pointee>, const Byte, Byte>;
		if (!obj) {
			return std::span<Element> {};
		}
		return std::span<Element>(reinterpret_cast<Element*>(obj), sizeof(Pointee));
	}
	else {
		static_assert(std::is_trivially_copyable_v<Value>, "Type must be trivially copyable for Byte conversion");
		// A temporary can only be read.
		using Element = std::conditional_t<std::is_const_v<Value> || !std::is_lvalue_reference_v<T>, const Byte, Byte>;
		return std::span<Element, sizeof(Value)>(reinterpret_cast<Element*>(std::addressof(obj)), sizeof(Value));
	}
}
}

export namespace feather {

using ByteArray = CowVector<Byte>;

} // namespace feather
