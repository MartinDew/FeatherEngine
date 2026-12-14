export module feather.framework:functions;

import std;

export {
template <class T, class TRet, class... TArgs>
constexpr std::function<TRet(TArgs...)> bind_method(TRet (T::*callback)(TArgs...), T* ptr) {
	if constexpr (sizeof...(TArgs) == 0) {
		return std::bind(callback, ptr);
	}
	else if constexpr (sizeof...(TArgs) == 1) {
		return std::bind(callback, ptr, std::placeholders::_1);
	}
	else if constexpr (sizeof...(TArgs) == 2) {
		return std::bind(callback, ptr, std::placeholders::_1, std::placeholders::_2);
	}
	else if constexpr (sizeof...(TArgs) == 3) {
		return std::bind(callback, ptr, std::placeholders::_1, std::placeholders::_2, std::placeholders::_3);
	}
	// If support needed for more, you can add it on top of this comment.
	else {
		static_assert(sizeof...(TArgs) <= 3, "BindMethod does not support this number of arguments.");
	}
	std::unreachable();
}

template <class... Ts>
struct Visitor : Ts... {
	using Ts::operator()...;
};
}

export namespace feather {

// The return type and parameter tuple of a member function pointer or a static function pointer.
template <class>
struct function_traits;

template <class C, class R, class... A>
struct function_traits<R (C::*)(A...)> {
	using ret = R;
	using args = std::tuple<A...>;
};
template <class C, class R, class... A>
struct function_traits<R (C::*)(A...) const> : function_traits<R (C::*)(A...)> {};
template <class C, class R, class... A>
struct function_traits<R (C::*)(A...) noexcept> : function_traits<R (C::*)(A...)> {};
template <class C, class R, class... A>
struct function_traits<R (C::*)(A...) const noexcept> : function_traits<R (C::*)(A...)> {};
template <class R, class... A>
struct function_traits<R (*)(A...)> {
	using ret = R;
	using args = std::tuple<A...>;
};

} // namespace feather
