export module feather.reflection:callable;

import std.compat;
import feather.framework;
import :variant;

export namespace feather {

class FEATHER_REFLECTION_API Callable {
	std::function<Variant(std::span<Variant>)> _internal_func;
	uint8_t _param_amount;

public:
	Callable();
	template <class TRet, class... TArgs>
		requires VariantBindable<TRet, TArgs...>
	Callable(std::function<TRet(TArgs...)> func);

	// Already marshalled: `func` reads its `param_amount` Variants itself.
	Callable(std::function<Variant(std::span<Variant>)> func, uint8_t param_amount);

	template <class TRet, class... TArgs>
		requires VariantBindable<TRet, TArgs...>
	Callable(TRet (*func_ptr)(TArgs...));

	Callable(Callable&&) = default;
	Callable(const Callable&) = default;
	Callable& operator=(const Callable&) = default;
	Callable& operator=(Callable&&) = default;

	Variant call(std::span<Variant> params) const;

	template <class... TArgs>
	Variant call(TArgs&&... args) const;

	bool is_valid() const;
};

} // namespace feather
