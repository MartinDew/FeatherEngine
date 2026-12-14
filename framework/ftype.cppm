export module feather.framework:ftype;

import std.compat;
import :static_string;

export namespace feather {

// Mirrors the C++ access of a member (or an explicit property attribute); gates
// script/editor access via Variant::get/set/call.
enum class AccessLevel : uint8_t {
	Public = 0,
	Protected,
	Private,
};

// Compile-time description of one property. Getter and Setter are each nullptr, a data member pointer, or an
// accessor member function pointer.
template <auto Getter, auto Setter>
struct PropertyDesc {
	static constexpr auto getter = Getter;
	static constexpr auto setter = Setter;

	StaticString name;
	AccessLevel getter_access = AccessLevel::Public;
	AccessLevel setter_access = AccessLevel::Public;
};

namespace ftype_detail {

template <class>
struct function_args;
template <class C, class R, class... A>
struct function_args<R (C::*)(A...)> {
	using type = std::tuple<std::decay_t<A>...>;
};
template <class C, class R, class... A>
struct function_args<R (C::*)(A...) const> : function_args<R (C::*)(A...)> {};
template <class C, class R, class... A>
struct function_args<R (C::*)(A...) noexcept> : function_args<R (C::*)(A...)> {};
template <class C, class R, class... A>
struct function_args<R (C::*)(A...) const noexcept> : function_args<R (C::*)(A...)> {};
template <class R, class... A>
struct function_args<R (*)(A...)> {
	using type = std::tuple<std::decay_t<A>...>;
};

template <class Tuple, size_t Skip, size_t... I>
auto tail_of(std::index_sequence<I...>) -> std::tuple<std::tuple_element_t<Skip + I, Tuple>...>;

} // namespace ftype_detail

// The tuple of the last N parameter types of a member or static function pointer, decayed.
template <auto Function, size_t N>
using default_args_t = decltype(ftype_detail::tail_of<
								typename ftype_detail::function_args<decltype(Function)>::type,
								std::tuple_size_v<typename ftype_detail::function_args<decltype(Function)>::type> - N>(
		std::make_index_sequence<N> {}
));

// Compile-time description of one method: a member function pointer or a static function pointer. A non-strict
// method is skipped when its signature isn't Variant-marshalable; a strict one fails the build.
template <auto Function, bool Strict = true, auto Defaults = nullptr>
struct MethodDesc {
	static constexpr auto function = Function;
	static constexpr bool strict = Strict;
	// Null, or a static function returning default_args_t<Function, N>: the values of the last N parameters.
	static constexpr auto defaults = Defaults;

	StaticString name;
	AccessLevel access = AccessLevel::Public;
};

// Compile-time description of a reflected type, specialized by codegen (see FType<Reflected> for the shape).
// Left undefined, so registering a type without a description is a compile error.
template <class T>
struct FType;

} // namespace feather
