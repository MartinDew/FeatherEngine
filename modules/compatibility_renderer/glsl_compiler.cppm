export module feather.compatibility_renderer:glsl_compiler;

import std.compat;

export namespace feather {

enum class GlslDialect : uint8_t {
	GLSL_330,
	GLSL_ES_300,
};

struct GlslShader {
	std::string vertex;
	std::string pixel;
};

struct SlangSource {
	// Names the module in error messages.
	std::string name;
	std::string code;
	std::string vertex_entry = "VSMain";
	std::string pixel_entry = "PSMain";
	// Where the source's #includes and imports are looked up.
	std::string include_directory;
};

// Compiles Slang to GLSL through SPIR-V, or returns the compiler's error. Slang's own GLSL output is always
// version 450. Varyings are matched by their location and must have one.
std::expected<GlslShader, std::string> compile_slang_to_glsl(const SlangSource& source, GlslDialect dialect);

} //namespace feather
