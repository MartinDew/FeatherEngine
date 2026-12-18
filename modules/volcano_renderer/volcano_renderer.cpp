module;

module feather.volcano_renderer;
import :window;
import :image_based_lighting;

namespace feather {

namespace
{

constexpr std::array samplers{
	vex::StaticTextureSampler::CreateSampler(vex::FilterMode::Linear, vex::AddressMode::Wrap),
	vex::StaticTextureSampler::CreateSampler(vex::FilterMode::Point, vex::AddressMode::Clamp),
};

void _execute_defered_deletions(vex::Graphics& gfx, std::vector<std::variant<vex::Buffer, vex::Texture>>& resourcesToDelete)
{
	for (const std::variant<vex::Buffer, vex::Texture>& resource : resourcesToDelete)
	{
		if (std::holds_alternative<vex::Texture>(resource))
		{
			gfx.DestroyTexture(std::get<vex::Texture>(resource));
		}

		if (std::holds_alternative<vex::Buffer>(resource))
		{
			gfx.DestroyBuffer(std::get<vex::Buffer>(resource));
		}
	}
	resourcesToDelete.clear();
}

}


VolcanoRenderer::VolcanoRenderer()
	: _gfx(
	  	vex::GraphicsCreateDesc {
			  .platformWindow = { .windowHandle =
										  _create_vex_window(DisplayServer::get()->get_main_window()),
								  .width = static_cast<uint32_t>(
										  DisplayServer::get()->get_main_window().properties.width
								  ),
								  .height = static_cast<uint32_t>(
										  DisplayServer::get()->get_main_window().properties.height
								  ) },
			  .enableGPUDebugLayer = false,
			  .enableGPUBasedValidation = false,
	  	}
	)
{
	_gfx.SetStaticSamplers(samplers);

	RenderContext rc = _create_render_context();

	auto BRDFLUT = IBL::build_brdf_lut(rc);

	_submit_context(std::move(rc));
}

void VolcanoRenderer::_render_scene(RenderScene capture)
{

}

void VolcanoRenderer::_on_resize()
{
	auto width = _window->properties.width;
	auto height = _window->properties.height;

	if (width == 0 || height == 0) {
		return;
	}

	_gfx.OnWindowResized(width, height);
}

RenderContext VolcanoRenderer::_create_render_context(vex::QueueType queue_type)
{
	return RenderContext{
		.r = *this,
		.gfx = _gfx,
		.sc = _shader_compiler,
		.ctx = _gfx.CreateCommandContext(queue_type)
	};
}

vex::SyncToken VolcanoRenderer::_submit_context(RenderContext&& rc)
{
	vex::SyncToken submitToken = _gfx.Submit(rc.ctx);
	_execute_defered_deletions(_gfx, rc.deleteAfterSubmit);
	return submitToken;
}

} //namespace feather
