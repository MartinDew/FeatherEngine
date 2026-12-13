export module feather.reflection:callable;

import std.compat;
import feather.framework;

namespace feather {

// Defined in :callable_templates, where VariantBindable is visible; Callable's constructors can't name it here.
template <class R, class... A>
struct VariantBindablePrivate;

} //namespace feather

export namespace feather {

class Variant;

class FEATHER_REFLECTION_API Callable {
	std::function<Variant(std::span<Variant>)> _internal_func;
	uint8_t _param_amount;

public:
	Callable();
	template <class TRet, class... TArgs>
		requires VariantBindablePrivate<TRet, TArgs...>::value
	Callable(std::function<TRet(TArgs...)> func);

	// Already marshalled: `func` reads its `param_amount` Variants itself.
	Callable(std::function<Variant(std::span<Variant>)> func, uint8_t param_amount);

	template <class TRet, class... TArgs>
		requires VariantBindablePrivate<TRet, TArgs...>::value
	Callable(TRet (*func_ptr)(TArgs...));

	Callable(Callable&&) = default;
	Callable(const Callable&) = default;
	Callable& operator=(const Callable&) = default;
	Callable& operator=(Callable&&) = default;
	~Callable();

	Variant call(std::span<Variant> params) const;

	template <class... TArgs>
	Variant call(TArgs&&... args) const;

	bool is_valid() const;
	// A std::function can't be compared, so only two invalid Callables are equal.
	bool operator==(const Callable& other) const;
};

} // namespace feather
