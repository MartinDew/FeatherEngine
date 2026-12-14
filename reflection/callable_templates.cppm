export module feather.reflection:callable_templates;

import std.compat;
import :callable;
import :variant;

export namespace feather {

template <class TRet, class... TArgs>
Callable::Function Callable::_marshal(std::function<TRet(TArgs...)> function) {
	static_assert(VariantBindable<TRet, TArgs...>, "Callable's return and parameter types must fit in a Variant");
	return [function = std::move(function)](std::span<Variant> params) {
		return invoke_with_variants<TRet, TArgs...>(function, params);
	};
}

template <class TRet, class... TArgs>
Callable::Callable(std::function<TRet(TArgs...)> function)
		: Callable(_marshal(std::move(function)), sizeof...(TArgs)) {}

template <class TRet, class... TArgs>
Callable::Callable(std::function<TRet(TArgs...)> function, std::vector<Variant> default_args)
		: Callable(_marshal(std::move(function)), sizeof...(TArgs), std::move(default_args)) {}

template <class TRet, class... TArgs>
Callable::Callable(TRet (*function_ptr)(TArgs...)) : Callable(std::function<TRet(TArgs...)>(function_ptr)) {}

template <class TRet, class... TArgs>
Callable::Callable(TRet (*function_ptr)(TArgs...), std::vector<Variant> default_args)
		: Callable(std::function<TRet(TArgs...)>(function_ptr), std::move(default_args)) {}

template <class... TArgs>
Variant Callable::call(TArgs&&... args) const {
	std::array<Variant, sizeof...(TArgs)> params { Variant(std::forward<TArgs>(args))... };
	return call(std::span<Variant>(params));
}

} // namespace feather
