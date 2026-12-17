module feather.resources;

import std;

namespace feather {

Extension::Extension(const std::string_view& name, const std::string_view& entry_point)
		: _extension_name(name)
		, _entry_point(entry_point) {}

void Extension::_destroy_self() noexcept {
	// The library stays mapped until the destructor has run inside it.
	std::shared_ptr<SharedLibrary> library = std::move(_library_handle);
	if (_destroy_fn)
		_destroy_fn(this);
	else
		RefCounted::_destroy_self();
}

} // namespace feather
