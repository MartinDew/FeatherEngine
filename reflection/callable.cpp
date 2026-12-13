module feather.reflection;

import std;

using namespace std::literals;

namespace feather {

Callable::Callable() : _internal_func { nullptr }, _param_amount(0) {}

Callable::Callable(std::function<Variant(std::span<Variant>)> func, uint8_t param_amount)
		: _internal_func { std::move(func) }
		, _param_amount { param_amount } {}

Callable::~Callable() = default;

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
	return _internal_func(params);
}

bool Callable::is_valid() const {
	return _internal_func != nullptr;
}

bool Callable::operator==(const Callable& other) const {
	return !is_valid() && !other.is_valid();
}

} //namespace feather
