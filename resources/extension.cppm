module;

#include <framework/reflection_macros.h>
#ifndef FEATHER_REFLECTION_PARSER
#include "extension.gen.h"
#endif

export module feather.resources:extension;

import std.compat;
import feather.framework;
import :resource;
import feather.reflection;
import feather.core;

export namespace feather {

class ExtensionFormatLoader;

FENUM()
enum class ExtensionType : uint8_t {
	Native, // C++ ABI: built with the same compiler and settings as the engine
	Extension, // C ABI
};

class FEATHER_RESOURCES_API Extension final : public Resource {
	FCLASS();

	friend class ExtensionFormatLoader;

	String _extension_name;
	String _entry_point;
	ExtensionType _type = ExtensionType::Native;
	std::optional<SharedLibrary> _library_handle;

public:
	Extension() = default;
	~Extension() override;

	Extension(
			const std::string_view& name,
			const std::string_view& entry_point,
			ExtensionType type = ExtensionType::Native
	);

	inline bool is_loaded() override { return _library_handle.has_value() && _library_handle.value().is_loaded(); }

	inline const String& get_name() const { return _extension_name; }
	inline const String& get_entry_point() const { return _entry_point; }
	inline ExtensionType get_type() const { return _type; }
};

} // namespace feather
