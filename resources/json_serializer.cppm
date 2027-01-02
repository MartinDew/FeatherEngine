export module feather.resources:json_serializer;

import std.compat;
import feather.framework;
import feather.reflection;
import :scene_resource;

export namespace feather {

// Converts Variants and scenes to and from JSON text. Errors say which value they are about.
class FEATHER_RESOURCES_API JsonSerializer {
public:
	// A value whose type JSON can't tell, such as a Vector3, is written with its type name. A resource must have a
	// file.
	static std::expected<String, String> serialize(const Variant& value);
	static std::expected<Variant, String> parse(std::string_view text, std::string_view source_name);

	// Resources without a file are written into the scene when their class is `embeddable`, and are an error otherwise.
	static std::expected<String, String> serialize_scene(const SceneEntity& root);
	// Loads the resources the scene uses. Classes and properties the engine doesn't have are skipped with a warning.
	static std::expected<SceneEntity, String> parse_scene(std::string_view text, std::string_view source_name);
};

} // namespace feather
