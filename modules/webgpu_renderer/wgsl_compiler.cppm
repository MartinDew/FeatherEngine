export module feather.webgpu_renderer:wgsl_compiler;

import std.compat;

export namespace feather {

struct WgslShader {
	std::string vertex;
	std::string pixel;
};

struct WgslSource {
	// Names the module in error messages.
	std::string name;
	std::string code;
	std::string vertex_entry = "VSMain";
	std::string pixel_entry = "PSMain";
	// Where the source's #includes and imports are looked up.
	std::string include_directory;
};

// Compiles Slang to WGSL, or returns the compiler's error. The entry points keep their names, and a combined
// texture and sampler becomes a texture at its binding and a sampler at the next one.
std::expected<WgslShader, std::string> compile_slang_to_wgsl(const WgslSource& source);

} //namespace feather
