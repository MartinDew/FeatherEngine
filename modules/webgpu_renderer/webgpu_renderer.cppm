module;

#include <framework/reflection_macros.h>

#ifndef FEATHER_REFLECTION_PARSER
#include "webgpu_renderer.gen.h"
#endif

export module feather.webgpu_renderer:renderer;

import std.compat;
import feather.rendering;

export namespace feather {

// Forward renderer for GPUs Vex cannot use, on whichever of Vulkan, DX12 and OpenGL 3.3 / ES 3.0 WebGPU finds.
// Draws lit meshes without shadows; custom shaders fall back to the standard material.
class FEATHER_WEBGPU_RENDERER_API WebGpuRenderer : public Renderer {
	FCLASS();

	// Everything that touches WebGPU, defined in the .cpp to keep its header out of the interface.
	struct Gpu;
	std::unique_ptr<Gpu> _gpu;

protected:
	void _render_scene(RenderScene capture) override;
	void _on_resize() override {}

public:
	WebGpuRenderer();
	~WebGpuRenderer() override;
};

} //namespace feather
