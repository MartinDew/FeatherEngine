module;

#include <framework/reflection_macros.h>

#ifndef FEATHER_REFLECTION_PARSER
#include "renderer.gen.h"
#endif

export module feather.rendering:renderer;

import std;
import feather.framework;
import feather.reflection;
import :render_scene;
import :render_target;
import feather.core;
import feather.resources;

export namespace feather {

class FEATHER_RENDERING_API Renderer : public Reflected {
	FCLASS();
	friend class RenderingServer;

protected:
	Renderer();

	// Target commands run on the thread that renders, in the order the server queued them.
	virtual void _create_target(RID target, const RenderTargetDesc& desc) = 0;
	virtual void _resize_target(RID target, uint32_t width, uint32_t height) = 0;
	virtual void _destroy_target(RID target) = 0;
	inline virtual void _reload_shaders() {}
	inline virtual void _read_back(RID target, const ReadbackRequest& request) { request.complete({}); }
	inline virtual void _compile_shader(Shader& shader) {}

public:
	[[method]]
	virtual void _render_scene(RenderScene capture) = 0;
	~Renderer() override = default;
};

} // namespace feather
