export module feather.reflection:callable_templates;

import :callable;
import :variant;

export namespace feather {

template <class TRet, class... TArgs>
	requires VariantBindable<TRet, TArgs...>
Callable::Callable(std::function<TRet(TArgs...)> func)
		: _internal_func { [func](std::span<Variant> params) {
			return invoke_with_variants<TRet, TArgs...>(func, params);
		} }
		, _param_amount { sizeof...(TArgs) } {}

template <class TRet, class... TArgs>
	requires VariantBindable<TRet, TArgs...>
Callable::Callable(TRet (*func_ptr)(TArgs...)) : Callable(std::function<TRet(TArgs...)>(func_ptr)) {}

template <class... TArgs>
Variant Callable::call(TArgs&&... args) const {
	if constexpr (sizeof...(args) == 0) {
		return call(std::span<Variant>());
	}
	else {
		Variant params[] = { args... };
		return call(std::span<Variant>(params, sizeof...(args)));
	}
}

} //namespace feather
