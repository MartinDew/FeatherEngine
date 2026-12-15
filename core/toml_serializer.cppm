module;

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

} // namespace feather
