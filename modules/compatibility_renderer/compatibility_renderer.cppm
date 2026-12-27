module;

#include <SDL3/SDL_video.h>
#include <framework/reflection_macros.h>

#ifndef FEATHER_REFLECTION_PARSER
#include "compatibility_renderer.gen.h"
#endif

export module feather.compatibility_renderer:renderer;

import std.compat;
import feather.rendering;

export namespace feather {

// Forward renderer for GPUs without Vulkan or DX12, on OpenGL 3.3 core or else OpenGL ES 3.0. Draws lit
// meshes without shadows; custom shaders fall back to the standard material.
class FEATHER_COMPATIBILITY_RENDERER_API CompatibilityRenderer : public Renderer {
	FCLASS();

	// OpenGL entry points, defined in the .cpp to keep the GL headers out of the interface.
	struct GlFunctions;

	struct MeshBuffers {
		uint32_t vertex_array = 0;
		uint32_t vertex_buffer = 0;
		uint32_t index_buffer = 0;
		int32_t index_count = 0;
	};

	std::unique_ptr<GlFunctions> _gl;
	SDL_Window* _sdl_window = nullptr;
	SDL_GLContext _context = nullptr;
	bool _is_es = false;

	uint32_t _program = 0;
	uint32_t _frame_buffer = 0;
	uint32_t _object_buffer = 0;
	uint32_t _white_texture = 0;

	std::unordered_map<std::shared_ptr<MeshData>, MeshBuffers> _mesh_cache;
	std::unordered_map<Ref<Texture>, uint32_t> _texture_cache;

	bool _warned_light_count = false;
	bool _warned_custom_shader = false;

	void _create_context();
	bool _try_create_context(const char* sdl_driver, int profile, int major, int minor);
	void _create_program();
	uint32_t _compile_stage(uint32_t stage, const char* source);
	uint32_t _create_texture(uint32_t width, uint32_t height, TextureFormat format, const uint8_t* pixels);

	void _upload_frame(const RenderScene& scene);
	const MeshBuffers& _get_or_create_mesh(const std::shared_ptr<MeshData>& mesh);
	uint32_t _get_or_create_texture(const Ref<Texture>& texture);
	void _free_unused_resources();
	void _delete_mesh(const MeshBuffers& mesh);

protected:
	void _render_scene(RenderScene capture) override;
	void _on_resize() override {}

public:
	CompatibilityRenderer();
	~CompatibilityRenderer() override;
};

} //namespace feather
