module;

#ifndef FEATHER_REFLECTION_PARSER
#include "volcano_renderer.gen.h"
#endif

export module feather.volcano_renderer:renderer;

import std.compat;
import feather.rendering;
import Vex;
import :render_context;
import :scene_definitions;
import :environment;
import :dirty_free_list;
import :shadows;
import :debug_manager;

export namespace feather {

class FEATHER_VOLCANO_RENDERER_API VolcanoRenderer : public Renderer {
	FCLASS();

public:
	VolcanoRenderer();

	void defer_delete_resource(std::vector<std::variant<vex::Buffer, vex::Texture>> deletions);
	void render_scene(RenderScene capture) override;

	void modify_shader_defines(std::vector<vex::ShaderDefine>& out_defines);

	[[method]]
	static void _register_settings();

	BufferView<RenderGPUScene::GPU> scene_buffer;
	BufferView<RenderView::GPU> view_buffer;
	BufferView<RenderMesh::GPU> mesh_buffer;
	BufferView<RenderMaterial::GPU> material_buffer;
	BufferView<RenderEntity::GPU> entities_buffer;
	BufferView<RenderLight::GPU> lights_buffer;

	TextureView scene_color;
	TextureView scene_depth;

	PBRMaterial default_material;
	Texture default_texture;

protected:
	void _on_resize() override;
	void _compile_material_shader(MaterialShader& shader) override;

private:
	RenderGPUScene::GPU _scene;
	RenderView::GPU _view;

	DirtyFreeList<RenderMesh> _meshes;
	DirtyFreeList<RenderMaterial> _materials;
	DirtyFreeList<RenderLight> _lights;

	RenderContext _create_render_context(vex::QueueType queue_type = vex::QueueType::Graphics);
	vex::SyncToken _submit_context(RenderContext&& rc);

	void _upload_gpu_scene(RenderContext& rc, const RenderScene& render_scene);
	void _render_frame(RenderContext& rc, const RenderScene& render_scene);
	void _draw_entities(RenderContext& rc, const RenderScene& render_scene);
	void _tonemap_pass(RenderContext& rc);

	void _resize_frame_buffers(RenderContext& rc);

	vex::BindlessHandle _update_view(RenderContext& rc, const Transform& view_transform, const Projection& view_projection);
	vex::BindlessHandle _update_entities(RenderContext& rc, const RenderScene& render_scene);
	vex::BindlessHandle _update_lights(RenderContext& rc, const RenderScene& render_scene);

	vex::BindlessHandle _update_meshes(RenderContext& rc, const RenderScene& render_scene);
	u32 _register_mesh(RenderContext& rc, MeshData* mesh_data);

	vex::BindlessHandle _update_materials(RenderContext& rc, const RenderScene& render_scene);
	u32 _register_material(RenderContext& rc, const Material* material);
	u32 _get_material_id(const Material* material);

	vex::Texture _register_texture(RenderContext& rc, const Texture* texture, std::string_view name, bool generate_mips);
	vex::Texture _get_texture(const Texture* texture);

	vex::Graphics _gfx;
	vex::ShaderCompiler _shader_compiler;

	Environment _environment;
	Shadows _shadows;
	DebugManager _debug_manager;

	std::unordered_map<const Material*, u32> _registered_materials;
	std::unordered_map<const MeshData*, u32> _registered_meshes;
	std::unordered_map<const Texture*, vex::Texture> _registered_textures;

	std::vector<std::variant<vex::Buffer, vex::Texture>> _defered_deletions;

	friend Shadows;
};


} //namespace feather
