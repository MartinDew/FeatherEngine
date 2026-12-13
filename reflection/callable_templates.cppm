export module feather.reflection:callable_templates;

import :callable;
import :variant;

export namespace feather {

template <class R, class... A>
struct variant_bindable {
	static constexpr bool value = VariantBindable<R, A...>;
};

template <class TRet, class... TArgs>
	requires variant_bindable<TRet, TArgs...>::value
Callable::Callable(std::function<TRet(TArgs...)> func)
		: _internal_func { [func](std::span<Variant> params) {
			return invoke_with_variants<TRet, TArgs...>(func, params);
		} }
		, _param_amount { sizeof...(TArgs) } {}

template <class TRet, class... TArgs>
	requires variant_bindable<TRet, TArgs...>::value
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
