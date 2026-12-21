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

export namespace feather {

class FEATHER_VOLCANO_RENDERER_API VolcanoRenderer : public Renderer {
	FCLASS();

public:
	VolcanoRenderer();
	void _render_scene(RenderScene capture) override;

	[[method]]
	static void _register_settings();

	BufferView<RenderGPUScene::GPU> scene_buffer;
	BufferView<RenderEnvironment::GPU> environment_buffer;

protected:
	void _on_resize() override;
	void _compile_material_shader(MaterialShader& shader) override;

private:
	RenderGPUScene::GPU scene;

	RenderContext _create_render_context(vex::QueueType queue_type = vex::QueueType::Graphics);
	vex::SyncToken _submit_context(RenderContext&& rc);

	void _upload_gpu_scene(RenderContext& rc, const RenderScene& render_scene);
	void _resize_frame_buffers(RenderContext& rc);

	// TODO: move environment stuff to separate file
	RenderEnvironment _environment;
	RenderScene::EnvironmentSettings _cached_environment_settings;

	void _update_scene_environment(RenderContext& rc, const RenderScene::EnvironmentSettings& env);

	void _cleanup_old_environment(RenderContext& rc, const RenderScene::EnvironmentSettings& env);
	void _set_no_environment(RenderContext& rc, const RenderScene::EnvironmentSettings& env);
	void _set_atmosphere_environment(RenderContext& rc, const RenderScene::EnvironmentSettings& env);
	void _set_skybox_environment(RenderContext& rc, const RenderScene::EnvironmentSettings& env);
	void _build_environment(RenderContext& rc);
	// ----

	vex::Graphics _gfx;
	vex::ShaderCompiler _shader_compiler;

	vex::Texture _sceneColor;

	void _defer_delete_resource(std::vector<std::variant<vex::Buffer, vex::Texture>> deletions);
	std::vector<std::variant<vex::Buffer, vex::Texture>> _defered_deletions;

};


} //namespace feather
