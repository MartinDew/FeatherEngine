module feather.reflection;

import std;

using namespace std::literals;

namespace feather {

struct Callable::State {
	Function function;
	std::vector<Variant> default_args;
};

Callable::Callable(Function function, uint8_t param_amount)
		: _state { function ? std::make_shared<const State>(State { std::move(function), {} }) : nullptr }
		, _param_amount { param_amount } {}

Callable::Callable(Function function, uint8_t param_amount, std::vector<Variant> default_args)
		: _state { function ? std::make_shared<const State>(State { std::move(function), std::move(default_args) })
							: nullptr }
		, _param_amount { param_amount } {
	fassert(!_state || _state->default_args.size() <= param_amount, "A Callable has more defaults than parameters");
}

bool Callable::is_valid() const {
	return _state != nullptr;
}

bool Callable::operator==(const Callable& other) const {
	return _state == other._state && _param_amount == other._param_amount;
}

Variant Callable::call(std::span<Variant> params) const {
	if (!is_valid()) {
		std::println(std::cout, "Attempting to call an invalid Callable");
		return {};
	}

	if (params.size() != _param_amount) {
		std::vector<Variant> padded = pad_with_defaults(params, _state->default_args, _param_amount);
		return _state->function(padded);
	}
	return _state->function(params);
}

} //namespace feather
