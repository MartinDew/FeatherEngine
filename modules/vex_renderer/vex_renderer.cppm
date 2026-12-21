module;

#include "vex_renderer.gen.h"
export module feather.vex_renderer:renderer;

import std.compat;
import feather.rendering;
import Vex;

#ifndef FEATHER_REFLECTION_PARSER
#include "vex_renderer.gen.h"
#endif

export namespace feather {

class FEATHER_VEX_RENDERER_API VexRenderer : public Renderer {
	FCLASS();

	// Core rendering resources
	vex::Graphics graphics;
	vex::ShaderCompiler _shader_compiler;

	// Render targets. Graphics presents through one swapchain, so at most one is a window.
	struct TargetData {
		RenderTargetDesc desc;
		// Texture targets only; a window target draws into the swapchain's present texture.
		vex::Texture color;
		vex::Texture depth;
	};
	std::unordered_map<RID, TargetData> _targets;

	// Shadow maps
	std::vector<vex::Texture> _shadow_maps;
	std::unordered_map<uint32_t, vex::BindlessHandle> _light_to_shadow_map_index;
	std::unordered_map<uint32_t, Matrix> _light_view_proj_cache;

	// GPU buffers
	vex::Buffer _camera_uniform_buffer;
	vex::Buffer _lights_structured_buffer;
	vex::Buffer _per_entity_uniform_buffer;
	vex::Buffer _material_buffer;

	// Resource caches
	struct MeshBuffers {
		vex::Buffer vertex_buffer;
		vex::Buffer index_buffer;
		uint32_t index_count = 0;
	};
	struct TextureGPUData {
		vex::Texture texture;
		vex::BindlessHandle bindless_handle;
	};
	std::unordered_map<std::shared_ptr<const MeshData>, MeshBuffers> _mesh_cache;
	std::unordered_map<const Texture*, TextureGPUData> _texture_cache;
	std::unordered_map<const Shader*, vex::DrawDesc> _shader_draw_desc_cache;

	// Default textures
	vex::Texture _default_white_texture;
	vex::Texture _default_normal_texture;
	vex::Texture _default_metallic_roughness_texture;
	vex::BindlessHandle _default_white_handle;
	vex::BindlessHandle _default_normal_handle;
	vex::BindlessHandle _default_mr_handle;

	// Shader pipeline states
	vex::DrawDesc _depth_pre_pass_desc;
	vex::DrawDesc _pbr_draw_desc;
	vex::DrawDesc _shadow_draw_desc;

	// Resolved shader filepaths (real path or "engine://shaders/..." virtual path)
	std::string _depth_prepass_path;
	std::string _pbr_forward_path;
	std::string _shadow_depth_path;

	[[get(public), set(public)]]
	bool _use_reverse_z;

	// Shader setup
	void _compile_engine_shaders();
	void _build_draw_descs();
	void _compile_shader(Shader& shader) override;
	std::string _get_shader_virtual_path(const Shader& shader) const;
	vex::DrawDesc& _get_or_build_shader_draw_desc(Shader& shader);

	// Helper methods
	vex::Texture _create_depth_texture(uint32_t width, uint32_t height);
	vex::Texture _create_color_texture(RenderTargetFormat format, uint32_t width, uint32_t height);
	vex::Texture _get_color_texture(const TargetData& target);
	void _destroy_textures(const TargetData& target);
	void _set_view_rect(const TargetData& target, const RenderView& view, vex::CommandContext& ctx) const;
	void _render_depth_pre_pass(
			const RenderScene& capture,
			const TargetData& target,
			const RenderView& view,
			vex::CommandContext& ctx,
			bool clear
	);
	void _render_shadow_pass(const RenderScene& capture, vex::CommandContext& ctx);
	void _render_forward_pass(
			const RenderScene& capture,
			const TargetData& target,
			const RenderView& view,
			vex::CommandContext& ctx,
			bool clear
	);
	void _upload_camera_uniforms(const RenderView& view, vex::CommandContext& ctx) const;
	void _upload_lights_buffer(const RenderScene& capture, vex::CommandContext& ctx);
	static vex::BufferBinding _vertex_buffer_binding(const MeshBuffers& mesh);
	MeshBuffers& _get_or_create_mesh_buffers(const std::shared_ptr<MeshData>& mesh, vex::CommandContext& ctx);
	TextureGPUData& _get_or_create_texture(const Texture* texture, vex::CommandContext& ctx);
	vex::BindlessHandle
	_get_texture_handle(const Texture* texture, vex::CommandContext& ctx, vex::BindlessHandle default_handle);
	Matrix _compute_light_view_proj(const Light& light, const RenderScene& capture) const;

	// Utility methods
	static Vector3 _compute_scene_center(const RenderScene& capture);
	static float _compute_scene_radius(const RenderScene& capture, const Vector3& center);
	static Matrix _compute_normal_matrix(const Matrix& modelMatrix);

	static vex::PlatformWindowHandle _create_vex_window(const NativeWindowHandle& native);

protected:
	void _render_scene(RenderScene capture) override;
	void _create_target(RID target, const RenderTargetDesc& desc) override;
	void _resize_target(RID target, uint32_t width, uint32_t height) override;
	void _destroy_target(RID target) override;
	void _reload_shaders() override;
	void _read_back(RID target, const ReadbackRequest& request) override;

public:
	VexRenderer();
};

} //namespace feather
