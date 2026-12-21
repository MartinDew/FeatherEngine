module;

#include <VexMacros.h>

module feather.volcano_renderer;
import :window;
import :image_based_lighting;
import :resource_helpers;
import :atmosphere;
import :vex_helpers;

namespace feather {

namespace
{

constexpr Setting<bool> gpu_validation_setting{"volcano_renderer/gpu_validation"};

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

std::string _get_shader_virtual_path(const MaterialShader& shader) {
	if (shader.is_path_based())
		return std::string(shader.get_source());
	auto resource_path = shader.get_path();
	return resource_path.empty() ? std::string("user://shaders/") + std::to_string(reinterpret_cast<uintptr_t>(&shader))
								 : std::string("user://shaders/") + resource_path.string();
}

}

VolcanoRenderer::VolcanoRenderer()
	: _gfx(
	  	vex::GraphicsCreateDesc {
			  .platformWindow = { .windowHandle = create_vex_window(*_window),
								  .width = static_cast<uint32_t>(_window->properties.width),
								  .height = static_cast<uint32_t>(_window->properties.height) },
			  .enableGPUDebugLayer = !VEX_SHIPPING,
			  .enableGPUBasedValidation = gpu_validation_setting.get(),
	  	}
	),
	_shader_compiler{
		vex::ShaderCompilerSettings{
			.shaderIncludeDirectories = {
				FileSystem::get()->to_disk_path("engine://shaders")
			}
		}
	}
{
	_gfx.SetStaticSamplers(samplers);

	RenderContext rc = _create_render_context();

	_environment.brdf_lut = image_based_lighting::build_brdf_lut(rc);

	_submit_context(std::move(rc));
}

void VolcanoRenderer::_render_scene(RenderScene capture)
{
	RenderContext rc = _create_render_context();

	_upload_gpu_scene(rc, capture);

	_resize_frame_buffers(rc);

	rc.ctx.Copy(_sceneColor, _gfx.GetCurrentPresentTexture());

	_submit_context(std::move(rc));

	_gfx.Present();

	_execute_defered_deletions(_gfx, _defered_deletions);
}

void VolcanoRenderer::_register_settings()
{
	auto settings = EngineSettings::get();
	settings->register_setting({
		.name = gpu_validation_setting.get_name(),
		.default_value = false,
		.description = "Enables GPU validation in the volcano renderer",
		.cli_long = "gpu_validation",
		.restart_required = true,
	});
}

void VolcanoRenderer::_on_resize()
{
	int width = _window->properties.width;
	int height = _window->properties.height;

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

void VolcanoRenderer::_upload_gpu_scene(RenderContext& rc, const RenderScene& render_scene)
{
	_update_scene_environment(rc, render_scene.get_environment());

	RenderGPUScene::GPU gpu_scene{
		//.lightBufferHandle = rc.gfx.GetBindlessHandle(lightsBuffer.GetSRV()),
		//.lightCount = lights.Count(),
		//.materialsBufferHandle = rc.gfx.GetBindlessHandle(materialsBuffer.GetSRV()),
		//.meshBufferHandle = rc.gfx.GetBindlessHandle(meshesBuffer.GetSRV()),
		//.objectBufferHandle = rc.gfx.GetBindlessHandle(objectsBuffer.GetSRV()),

		//.raytracingSceneHandle = vex_helpers::GetBindlessHandleChecked(rc, raytracingSceneBuffer.GetCBVChecked()),
		.environmentBufferHandle = vex_helpers::get_bindless_handle_checked(rc, environment_buffer.get_cbv_checked()),
		//.viewBufferHandle = rc.gfx.GetBindlessHandle(viewBuffer.GetCBV()),
	};
	buffer_helpers::cache_upload_buffer(rc, *scene_buffer, vex::BufferDesc::CreateGenericBufferDesc("GPU Scene", byte_utils::size_of(gpu_scene)), byte_utils::as_bytes(gpu_scene));
}

void VolcanoRenderer::_resize_frame_buffers(RenderContext& rc)
{
	texture_helpers::cache_texture(_gfx, _sceneColor, vex::TextureDesc::CreateTexture2DDesc(
		"Scene Color",
		vex::TextureFormat::BGRA8_UNORM,
		_window->properties.width,
		_window->properties.height,
		1,
		vex::TextureUsage::ShaderRead | vex::TextureUsage::RenderTarget
	));

	rc.ctx.ClearTexture(_sceneColor, vex::TextureClearValue{
		.color = { 0.7f, 0.7f, 0.9f, 1.0f }
	});
}

void VolcanoRenderer::_update_scene_environment(RenderContext& rc, const RenderScene::EnvironmentSettings& env)
{
	if (_cached_environment_settings == env)
	{
		return;
	}

	_cached_environment_settings = env;

	_cleanup_old_environment(rc, env);

	_environment.type = env.type;

	using enum RenderScene::EnvironmentSettings::EnvironmentType;
	switch (env.type) {
		case EquirectangularSkybox:
		case CubeMapSkybox:
			_set_skybox_environment(rc, env);
			break;
		case Atmosphere:
			_set_atmosphere_environment(rc, env);
			break;
		default:
			_set_no_environment(rc, env);
			break;
	}

	_build_environment(rc);

	scene.environmentBufferHandle = rc.gfx.GetBindlessHandle(environment_buffer.get_cbv());
}

void VolcanoRenderer::_cleanup_old_environment(RenderContext& rc, const RenderScene::EnvironmentSettings& env)
{
	if (_environment.type == env.type)
	{
		return;
	}

	using enum RenderScene::EnvironmentSettings::EnvironmentType;
	switch (env.type) {
	case EquirectangularSkybox:
	case CubeMapSkybox:
		_defer_delete_resource({
			_environment.skybox_texture,
		});
		_environment.skybox_texture = {};
		break;
	case Atmosphere:
		_defer_delete_resource({
			_environment.atmosphere_params_buffer,
			_environment.atmosphere.sky_view_lut,
			_environment.atmosphere.aerial_perspective_lut,
		});
		_environment.atmosphere = {};
		break;
	default:
		break;
	}
}

void VolcanoRenderer::_set_no_environment(RenderContext& rc, const RenderScene::EnvironmentSettings& env)
{
}

void VolcanoRenderer::_set_atmosphere_environment(RenderContext& rc, const RenderScene::EnvironmentSettings& env)
{
	_defer_delete_resource({
		_environment.atmosphere.transmittance_lut,
		_environment.atmosphere.sky_view_lut,
		_environment.atmosphere.aerial_perspective_lut,
	});

	_environment.atmosphere.atmosphere_center = env.atmosphere_parameters.atmosphere_center;
	_environment.atmosphere.ground_height = env.atmosphere_parameters.ground_height;
	_environment.atmosphere.sun_direction = env.atmosphere_parameters.sun_direction;
	_environment.atmosphere.sun_color_and_intensity = env.atmosphere_parameters.sun_color_and_intensity;
	_environment.atmosphere.top_atmosphere_height = env.atmosphere_parameters.top_atmosphere_height;
	_environment.atmosphere.mie_scatt_scale = env.atmosphere_parameters.mie_scatt_scale;
	_environment.atmosphere.mie_extinction_scale = env.atmosphere_parameters.mie_extinction_scale;
	_environment.atmosphere.rayleigh_scale = env.atmosphere_parameters.rayleigh_scale;
	_environment.atmosphere.ozone_scale = env.atmosphere_parameters.ozone_scale;
	//_environment.atmosphere.sky_view_lut = atmosphere::build_sky_view_lut(rc);
	//_environment.atmosphere.aerial_perspective_lut = atmosphere::build_aerial_perspective_lut(rc);
	_environment.atmosphere.transmittance_lut = atmosphere::build_transmittance_lut(rc, _environment.atmosphere);

	RenderAtmosphere::GPU gpu_atmosphere{
		.sun_color_and_intensity = _environment.atmosphere.sun_color_and_intensity,
		.sun_direction = _environment.atmosphere.sun_direction,
		.ground_height = _environment.atmosphere.ground_height,
		.atmosphere_center = _environment.atmosphere.atmosphere_center,
		.top_atmosphere_height = _environment.atmosphere.top_atmosphere_height,
		.mie_scatt_scale = _environment.atmosphere.mie_scatt_scale,
		.mie_extinction_scale = _environment.atmosphere.mie_extinction_scale,
		.rayleigh_scale = _environment.atmosphere.rayleigh_scale,
		.ozone_scale = _environment.atmosphere.ozone_scale,
		.transmittance_lut_handle = vex_helpers::get_bindless_handle_checked(rc, _environment.atmosphere.transmittance_lut.get_srv_checked()),
		.sky_view_lut_handle = vex_helpers::get_bindless_handle_checked(rc, _environment.atmosphere.sky_view_lut.get_srv_checked()),
		.aerial_perspective_lut_handle = vex_helpers::get_bindless_handle_checked(rc, _environment.atmosphere.aerial_perspective_lut.get_srv_checked())
	};

	buffer_helpers::cache_upload_buffer(rc, *_environment.atmosphere_params_buffer, vex::BufferDesc::CreateUniformBufferDesc("Atmosphere", byte_utils::size_of(gpu_atmosphere)), byte_utils::as_bytes(gpu_atmosphere));
}

void VolcanoRenderer::_set_skybox_environment(RenderContext& rc, const RenderScene::EnvironmentSettings& env)
{
	fassert(env.skybox_texture.is_valid());
	switch (env.type)
	{
	case RenderScene::EnvironmentSettings::EnvironmentType::CubeMapSkybox:
		_environment.skybox_texture = texture_helpers::create_cubemap_from_texture(rc, "Skybox", *env.skybox_texture);
		break;
	case RenderScene::EnvironmentSettings::EnvironmentType::EquirectangularSkybox:
		_environment.skybox_texture = texture_helpers::create_and_upload_texture(rc, "Skybox", *env.skybox_texture);
		break;
	default:
		fassert(false);
	}
	rc.ctx.Barrier(_environment.skybox_texture, vex::RHIBarrierAccess::ShaderRead);
}

void VolcanoRenderer::_build_environment(RenderContext& rc)
{
	VEX_GPU_SCOPED_EVENT(rc.ctx, "Build environment")

    for (auto& probe : _environment.environment_probes)
    {
    	_defer_delete_resource({
    		probe.irradiance_map,
    		probe.prefiltererd_environment_map
    	});
    }
    _environment.environment_probes.resize(1);
    _environment.env_shs.resize(1);

    buffer_helpers::cache_buffer(rc.gfx, *_environment.env_sh_buffer, vex::BufferDesc::CreateGenericBufferDesc("SH Probes", byte_utils::size_of(_environment.env_shs), true));

    vex::Texture environment_map = image_based_lighting::build_environment_map_from_sky(rc, _environment, 512);
    image_based_lighting::compute_radiance_sh(rc, environment_map, _environment.env_sh_buffer, 0);

    RenderEnvironmentProbe probe;
    probe.irradiance_map = image_based_lighting::build_irradiance_map(rc, environment_map);
    probe.prefiltererd_environment_map = image_based_lighting::build_prefiltered_env_map(rc, environment_map);
    probe.shIndex = 0;

    _environment.environment_probes[probe.shIndex] = std::move(probe);

    std::vector gpu_probes{
        RenderEnvironmentProbe::GPU{
            .irradiance_map = rc.gfx.GetBindlessHandle(probe.irradiance_map.get_srv()),
            .prefiltererd_environment_map = rc.gfx.GetBindlessHandle(probe.prefiltererd_environment_map.get_srv()),
            .prefiltered_env_map_mip_count = probe.prefiltererd_environment_map->desc.mips
        }
    };

	_defer_delete_resource({ environment_map });

    buffer_helpers::cache_upload_buffer(rc, *_environment.env_probe_buffer,
        vex::BufferDesc::CreateGenericBufferDesc("Environment Probes", byte_utils::size_of(gpu_probes)),
        byte_utils::as_bytes(gpu_probes));

    RenderEnvironment::GPU gpu_render_env{
        .skybox_handle = vex_helpers::get_bindless_handle_checked(rc, _environment.skybox_texture.get_srv_checked()),
        .atmosphere_buffer_handle = vex_helpers::get_bindless_handle_checked(rc, _environment.atmosphere_params_buffer.get_cbv_checked()),
        .brdf_lut_handle = rc.gfx.GetBindlessHandle(_environment.brdf_lut.get_srv()),
        .env_probe_buffer_handle = vex_helpers::get_bindless_handle_checked(rc, _environment.env_probe_buffer.get_srv_checked()),
        .num_env_probes = static_cast<u32>(_environment.environment_probes.size()),
        .env_sh_buffer_handle = vex_helpers::get_bindless_handle_checked(rc, _environment.env_sh_buffer.get_srv_checked()),
    };

    buffer_helpers::cache_upload_buffer(rc, *environment_buffer, vex::BufferDesc::CreateUniformBufferDesc("Render Environment", byte_utils::size_of(gpu_render_env)), byte_utils::as_bytes(gpu_render_env));
}


void VolcanoRenderer::_defer_delete_resource(std::vector<std::variant<vex::Buffer, vex::Texture>> deletions)
{
	_defered_deletions.append_range(deletions);
}

void VolcanoRenderer::_compile_material_shader(MaterialShader& shader)
{
	Renderer::_compile_material_shader(shader);
	if (!shader.is_valid())
		return;

	std::string filepath = _get_shader_virtual_path(shader);
	auto compile = [&](std::string_view entry, vex::ShaderType type) {
		vex::ShaderKey key {
			.filepath = filepath,
			.entryPoint = std::string(entry),
			.type = type,
			.defines = {},
			.compiler = vex::ShaderCompilerBackend::Slang,
		};
		if (shader.is_source_based())
			_shader_compiler.CompileShaderFromSourceCode(key, shader.get_source());
		else
			_shader_compiler.CompileShaderFromFilepath(key);
	};

	compile(shader.get_vertex_entry(), vex::ShaderType::VertexShader);
	compile(shader.get_pixel_entry(), vex::ShaderType::PixelShader);
}

} //namespace feather
