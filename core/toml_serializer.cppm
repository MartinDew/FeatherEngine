module;
#include "framework/reflection_macros.h"
#include "toml_serializer.gen.h"
export module feather.core:toml_serializer;

import std;
import feather.framework;
import feather.reflection;

export namespace feather {

// Converts between TOML text and flat (name, Variant) lists. Nested tables join their keys with '/', so
// `[display] window_mode = "x"` is the entry "display/window_mode". It knows nothing about settings.
class FEATHER_CORE_API TomlSerializer {
public:
	using Entry = std::pair<String, Variant>;

	// Dates and times become STRING and a table inside an array is an error. Errors carry line and column.
	static std::expected<std::vector<Entry>, String> parse(std::string_view text, std::string_view source_name);

	// PATH is written as a string and Vector2/3/4, Color and Quaternion as float arrays; other types are an error.
	static std::expected<String, String> serialize(std::span<const Entry> entries);
};

// Helper class  to let you build some TOML text from entries without having to create a vector of entries first. It
// doesn't check for duplicate keys.
class FEATHER_CORE_API TomlBuilder final {
	FCLASS(novtable);
	CowVector<TomlSerializer::Entry> _entries;

public:
	[[method]]
	TomlBuilder& add_entry(const String& key, const Variant& value);
	[[method]]
	String build() const;
};

} // namespace feather
