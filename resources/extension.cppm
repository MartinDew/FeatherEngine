module;

#include <framework/reflection_macros.h>
#ifndef FEATHER_REFLECTION_PARSER
#include "extension.gen.h"
#endif

export module feather.resources:extension;

import std;
import feather.framework;
import :resource;
import feather.reflection;
import feather.core;

export namespace feather {

class ExtensionFormatLoader;

class FEATHER_RESOURCES_API Extension final : public Resource {
	FCLASS();

	friend class ExtensionFormatLoader;

	String _extension_name;
	String _entry_point;
	std::optional<SharedLibrary> _library_handle;
	// Frees the extension inside its own library, whose heap allocated it.
	void (*_destroy_fn)(Extension*) = nullptr;

protected:
	void _destroy_self() noexcept;

public:
	Extension() = default;
	~Extension() override;

	Extension(const std::string_view& name, const std::string_view& entry_point);

	inline bool is_loaded() override { return _library_handle.has_value() && _library_handle.value().is_loaded(); }

	inline const String& get_name() const { return _extension_name; }
	inline const String& get_entry_point() const { return _entry_point; }
};

} // namespace feather
