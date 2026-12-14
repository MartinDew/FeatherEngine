export module feather.reflection:callable_templates;

import std.compat;
import :callable;
import :variant;

export namespace feather {

template <class TRet, class... TArgs>
Callable::Callable(std::function<TRet(TArgs...)> function) : Callable(std::move(function), std::vector<Variant> {}) {}

template <class TRet, class... TArgs>
Callable::Callable(std::function<TRet(TArgs...)> function, std::vector<Variant> default_args)
		: Callable(
				  Function { [function](std::span<Variant> params) {
					  return invoke_with_variants<TRet, TArgs...>(function, params);
				  } },
				  sizeof...(TArgs),
				  std::move(default_args)
		  ) {
	static_assert(VariantBindable<TRet, TArgs...>, "Callable's return and parameter types must fit in a Variant");
}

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
