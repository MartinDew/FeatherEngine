export module feather.reflection:callable;

import std.compat;
import feather.framework;

export namespace feather {

class Variant;

class FEATHER_REFLECTION_API Callable {
	using Function = std::function<Variant(std::span<Variant>)>;

	// Copies share the target, so a copy compares equal to its source.
	std::shared_ptr<const Function> _function;
	uint8_t _param_amount = 0;

public:
	Callable() = default;

	// Already marshalled: `function` reads its `param_amount` Variants itself.
	Callable(Function function, uint8_t param_amount);

	// Defined in :callable_templates, where Variant is complete; their VariantBindable check is a static_assert there.
	template <class TRet, class... TArgs>
	Callable(std::function<TRet(TArgs...)> function);

	template <class TRet, class... TArgs>
	Callable(TRet (*function_ptr)(TArgs...));

	Variant call(std::span<Variant> params) const;

	template <class... TArgs>
	Variant call(TArgs&&... args) const;

	// Out of line: instantiating code on the function type here makes GCC fail importers with "recursive lazy load".
	bool is_valid() const;
	// Equal when one is a copy of the other, or both are invalid.
	bool operator==(const Callable& other) const = default;
};

} // namespace feather
