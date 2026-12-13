export module feather.reflection:callable;

import std.compat;
import feather.framework;
import :variant_type;

export namespace feather {

class FEATHER_REFLECTION_API Callable {
	using Function = std::function<Variant(std::span<Variant>)>;

	// Copies share the target, so a copy compares equal to its source.
	std::shared_ptr<const Function> _function;
	uint8_t _param_amount = 0;

public:
	Callable() = default;

	// Already marshalled: `function` reads its `param_amount` Variants itself.
	Callable(Function function, uint8_t param_amount);

	// The templates below are defined in :variant, where Variant is complete.
	template <class TRet, class... TArgs>
		requires VariantBindable<TRet, TArgs...>
	Callable(std::function<TRet(TArgs...)> function);

	template <class TRet, class... TArgs>
		requires VariantBindable<TRet, TArgs...>
	Callable(TRet (*function_ptr)(TArgs...));

	Variant call(std::span<Variant> params) const;

	template <class... TArgs>
	Variant call(TArgs&&... args) const;

	bool is_valid() const { return _function != nullptr; }
	// Equal when one is a copy of the other, or both are invalid.
	bool operator==(const Callable& other) const = default;
};

} // namespace feather
