export module feather.reflection:callable;

import std.compat;
import feather.framework;

export namespace feather {

class FEATHER_REFLECTION_API Variant;

class FEATHER_REFLECTION_API Callable {
	using Function = std::function<Variant(std::span<Variant>)>;

	struct State;

	// Copies share the state, so a copy compares equal to its source.
	std::shared_ptr<const State> _state;
	uint8_t _param_amount = 0;

	// Wraps `function` to read its arguments from Variants. Defined in :callable_templates.
	template <class TRet, class... TArgs>
	static Function _marshal(std::function<TRet(TArgs...)> function);

public:
	Callable() = default;

	// Already marshalled: `function` reads its `param_amount` Variants itself.
	explicit Callable(Function function, uint8_t param_amount);
	// `default_args` are the values of the last parameters, used when a call leaves them out.
	explicit Callable(Function function, uint8_t param_amount, std::vector<Variant> default_args);

	// Defined in :callable_templates, where Variant is complete; their VariantBindable check is a static_assert there.
	template <class TRet, class... TArgs>
	explicit Callable(std::function<TRet(TArgs...)> function);

	template <class TRet, class... TArgs>
	explicit Callable(std::function<TRet(TArgs...)> function, std::vector<Variant> default_args);

	template <class TRet, class... TArgs>
	explicit Callable(TRet (*function_ptr)(TArgs...));

	template <class TRet, class... TArgs>
	explicit Callable(TRet (*function_ptr)(TArgs...), std::vector<Variant> default_args);

	Variant call(std::span<Variant> params) const;

	template <class... TArgs>
	Variant call(TArgs&&... args) const;

	// Both defined out of line: comparing the function here instantiates std::span<Variant> while Variant is
	// incomplete, which GCC modules and MSVC's STL reject.
	bool is_valid() const;
	// Equal when one is a copy of the other, or both are invalid.
	bool operator==(const Callable& other) const;
};

} // namespace feather
