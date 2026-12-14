module feather.reflection;

import std;

using namespace std::literals;

namespace feather {

Callable::Callable(Function function, uint8_t param_amount)
		: _function { function ? std::make_shared<const Function>(std::move(function)) : nullptr }
		, _param_amount { param_amount } {}

bool Callable::is_valid() const {
	return _function != nullptr;
}

bool Callable::operator==(const Callable& other) const {
	return _function == other._function && _param_amount == other._param_amount;
}

Variant Callable::call(std::span<Variant> params) const {
	if (!is_valid()) {
		std::println(std::cout, "Attempting to call an invalid Callable");
		return {};
	}

	if (params.size() != _param_amount) {
		fassert(false,
				std::format(
						"Callable called with incorrect number of parameters. Expected {} and got {}",
						_param_amount,
						params.size()
				));
	}
	return (*_function)(params);
}

} //namespace feather
