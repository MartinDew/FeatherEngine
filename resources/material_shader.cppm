module;

#include <framework/reflection_macros.h>
#ifndef FEATHER_REFLECTION_PARSER
#include "material_shader.gen.h"
#endif

export module feather.resources:shader;

import std.compat;
import feather.framework;
import :resource;
import feather.reflection;

export namespace feather {

class FEATHER_RESOURCES_API MaterialShader : public Resource {
	FCLASS();

	enum class ShaderSourceType : uint8_t {
		INVALID = 0,
		PATH,
		SOURCE,
	};

	ShaderSourceType _shader_source_type = ShaderSourceType::INVALID;
	String _shader_source = "";
	String _vertex_entry = "VSMain";
	String _pixel_entry = "PSMain";

public:
	MaterialShader() = default;

	void set_shader_path(std::string_view path);
	void set_shader_code(std::string_view code);
	inline void set_vertex_entry(std::string_view entry) { _vertex_entry = entry; }
	inline void set_pixel_entry(std::string_view entry) { _pixel_entry = entry; }

	bool is_valid() const;
	inline bool is_path_based() const { return _shader_source_type == ShaderSourceType::PATH; }
	inline bool is_source_based() const { return _shader_source_type == ShaderSourceType::SOURCE; }
	inline std::string_view get_source() const { return _shader_source; }
	inline std::string_view get_vertex_entry() const { return _vertex_entry; }
	inline std::string_view get_pixel_entry() const { return _pixel_entry; }
};

} //namespace feather
