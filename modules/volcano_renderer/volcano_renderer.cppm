module;

#ifndef FEATHER_REFLECTION_PARSER
#include "volcano_renderer.gen.h"
#endif

export module feather.volcano_renderer:renderer;

import std.compat;
import feather.rendering;
import Vex;
import :render_context;

export namespace feather {

class FEATHER_VOLCANO_RENDERER_API VolcanoRenderer : public Renderer {
	FCLASS();

public:
	VolcanoRenderer();
	void _render_scene(RenderScene capture) override;

protected:
	void _on_resize() override;

	RenderContext _create_render_context(vex::QueueType queue_type = vex::QueueType::Graphics);
	vex::SyncToken _submit_context(RenderContext&& rc);

	vex::Graphics _gfx;
	vex::ShaderCompiler _shader_compiler;
};


} //namespace feather
