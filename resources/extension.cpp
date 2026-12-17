module feather.resources;

import std;

namespace feather {

Extension::Extension(const std::string_view& name, const std::string_view& entry_point)
		: _extension_name(name)
		, _entry_point(entry_point) {}

// Out of line, so the vtable and destructor belong to the engine and not to a library that creates an Extension. The
// library handle is destroyed first, once nothing of the library is left to run.
Extension::~Extension() = default;

} // namespace feather
