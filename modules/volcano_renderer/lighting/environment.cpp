module;

#include <VexMacros.h>

module feather.volcano_renderer;

import Vex;
import :scene_definitions;
import :render_context;
import :compute_utils;
import :vex_helpers;
import :resource_helpers;
import :image_based_lighting;
import :atmosphere;

namespace feather
{

void Environment::init(RenderContext& rc)
{
	_environment.brdf_lut = image_based_lighting::build_brdf_lut(rc);
}

void Environment::render(RenderContext& rc) const
{
	VEX_GPU_SCOPED_EVENT(rc.ctx, "render_environment")

	using enum RenderScene::EnvironmentSettings::Type;
	switch (_environment.type) {
	case CubeMapSkybox:
	case EquirectangularSkybox:
		_render_skybox(rc);
		break;
	case Atmosphere:
		_render_atmosphere(rc);
		break;
	default:
		break;
	}
}

vex::BindlessHandle Environment::update(RenderContext& rc, const RenderScene::EnvironmentSettings& env)
{
	if (_cached_environment_settings == env)
	{
		return _environment_buffer->handle.IsValid() ? rc.gfx.GetBindlessHandle(_environment_buffer.get_cbv()) : vex::GInvalidBindlessHandle;
	}

	_cached_environment_settings = env;

	_cleanup_old_environment(rc, env);

	_environment.type = env.type;

	using enum RenderScene::EnvironmentSettings::Type;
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

	_build(rc);

	return rc.gfx.GetBindlessHandle(_environment_buffer.get_cbv());
}

void Environment::_build(RenderContext& rc)
{
	VEX_GPU_SCOPED_EVENT(rc.ctx, "build_environment")

    for (auto& probe : _environment.environment_probes)
    {
    	rc.r.defer_delete_resource({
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

	rc.r.defer_delete_resource({ environment_map });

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

    buffer_helpers::cache_upload_buffer(rc, *_environment_buffer, vex::BufferDesc::CreateUniformBufferDesc("Render Environment", byte_utils::size_of(gpu_render_env)), byte_utils::as_bytes(gpu_render_env));
}

void Environment::_cleanup_old_environment(RenderContext& rc, const RenderScene::EnvironmentSettings& env)
{
	if (_environment.type == env.type)
	{
		return;
	}

	using enum RenderScene::EnvironmentSettings::Type;
	switch (env.type) {
	case EquirectangularSkybox:
	case CubeMapSkybox:
		rc.r.defer_delete_resource({
			_environment.skybox_texture,
		});
		_environment.skybox_texture = {};
		break;
	case Atmosphere:
		rc.r.defer_delete_resource({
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

void Environment::_set_no_environment(RenderContext& rc, const RenderScene::EnvironmentSettings& env)
{
}

void Environment::_set_atmosphere_environment(RenderContext& rc, const RenderScene::EnvironmentSettings& env)
{
	VEX_GPU_SCOPED_EVENT(rc.ctx, "set_atmosphere_environment")

	rc.r.defer_delete_resource({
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

void Environment::_set_skybox_environment(RenderContext& rc, const RenderScene::EnvironmentSettings& env)
{
	fassert(env.skybox_texture.is_valid());
	switch (env.type)
	{
	case RenderScene::EnvironmentSettings::Type::CubeMapSkybox:
		_environment.skybox_texture = texture_helpers::create_cubemap_from_texture(rc, "Skybox", *env.skybox_texture);
		break;
	case RenderScene::EnvironmentSettings::Type::EquirectangularSkybox:
		_environment.skybox_texture = texture_helpers::create_and_upload_texture(rc, "Skybox", *env.skybox_texture);
		break;
	default:
		fassert(false);
	}
	rc.ctx.Barrier(_environment.skybox_texture, vex::RHIBarrierAccess::ShaderRead);
}


void Environment::_render_skybox(RenderContext& rc) const
{
	VEX_GPU_SCOPED_EVENT(rc.ctx, "render_skybox")

	using enum RenderScene::EnvironmentSettings::Type;
	fassert(_environment.skybox_texture);
	fassert(_environment.type == CubeMapSkybox || _environment.type == EquirectangularSkybox);

	vex::DrawDesc drawDesc{
		.vertexShader = rc.sc.GetShaderView({
			.filepath = FileSystem::get()->to_disk_path("engine://shaders/sky/skybox.hlsl").string(),
			.entryPoint = "VSMain",
			.type = vex::ShaderType::VertexShader,
		}),
		.pixelShader = rc.sc.GetShaderView({
			.filepath = FileSystem::get()->to_disk_path("engine://shaders/sky/skybox.hlsl").string(),
			.entryPoint = "PSMain",
			.type = vex::ShaderType::PixelShader,
			.defines = {
				{ "ENVIRONMENT_TYPE", std::to_string(std::to_underlying(_environment.type)) }
			}
		}),
		.depthStencilState = {
			.depthTestEnabled = true,
			.depthWriteEnabled = false,
			.depthCompareOp = vex::CompareOp::Less,
		}
	};

	struct PassUniforms
	{
		vex::BindlessHandle view_buffer_handle;
		vex::BindlessHandle environment_data_handle;
	};

	auto DSV = rc.r.scene_depth.get_dsv();
	rc.ctx.Draw(
		drawDesc,
		{
			.renderTargets = { rc.r.scene_color.get_rtv() },
			.depthStencil = &DSV,
		},
		vex::ConstantBinding(PassUniforms{
			.view_buffer_handle = rc.gfx.GetBindlessHandle(rc.r.view_buffer.get_cbv()),
			.environment_data_handle = rc.gfx.GetBindlessHandle(_environment_buffer.get_cbv())
		}),
		{},
		36
	);
}

void Environment::_render_atmosphere(RenderContext& rc) const
{
	VEX_GPU_SCOPED_EVENT(rc.ctx, "render_atmosphere")

	vex::DrawDesc drawDesc{
        .vertexShader = rc.sc.GetShaderView({
            .filepath = FileSystem::get()->to_disk_path("engine://shaders/sky/atmosphere.hlsl").string(),
            .entryPoint = "VSMain",
            .type = vex::ShaderType::VertexShader,
            .defines = {
                { "SAMPLE_COUNT", "32" }
            }
        }),
        .pixelShader = rc.sc.GetShaderView({
            .filepath = FileSystem::get()->to_disk_path("engine://shaders/sky/atmosphere.hlsl").string(),
            .entryPoint = "PSMain",
            .type = vex::ShaderType::PixelShader,
            .defines = {
                { "SAMPLE_COUNT", "32" }
            }
        }),
        .depthStencilState = {
            .depthTestEnabled = false,
            .depthWriteEnabled = false
        },
        .colorBlendState = {
            .attachments {
                {
                    .blendEnabled = true,
                    .srcColorBlendFactor = vex::BlendFactor::One,
                    // Set to one after fix
                    .dstColorBlendFactor = vex::BlendFactor::One,
                }
            }
        }
    };

    struct Uniforms
    {
        vex::BindlessHandle sceneBufferHandle;
        vex::BindlessHandle transmittanceLUTHandle;
        vex::BindlessHandle atmosphereBufferHandle;
        vex::BindlessHandle sceneDepth;
    } uniforms {
        .sceneBufferHandle = rc.gfx.GetBindlessHandle(rc.r.scene_buffer.get_cbv()),
        .transmittanceLUTHandle = rc.gfx.GetBindlessHandle(_environment.atmosphere.transmittance_lut.get_srv()),
        .atmosphereBufferHandle = rc.gfx.GetBindlessHandle(_environment.atmosphere_params_buffer.get_cbv()),
        .sceneDepth = vex_helpers::get_bindless_handle_checked(rc, rc.r.scene_depth.get_srv_checked())
    };

	rc.ctx.Barrier(rc.r.scene_depth, vex::RHIBarrierAccess::ShaderRead);

    rc.ctx.Draw(
        drawDesc,
		{ .renderTargets = { rc.r.scene_color.get_rtv() }, },
        vex::ConstantBinding{uniforms},
        {},
        3);
}

}