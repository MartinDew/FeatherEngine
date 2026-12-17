module feather.resources;

import std;

namespace feather {

Extension::Extension(const std::string_view& name, const std::string_view& entry_point)
		: _extension_name(name)
		, _entry_point(entry_point) {}

Extension::~Extension() {
	_destroy_self();
	// Destructors are called buttom up, so the library stays mapped until the destructor has run inside it.
}

void Extension::_destroy_self() noexcept {
	if (_destroy_fn)
		_destroy_fn(this);
}

} // namespace feather
