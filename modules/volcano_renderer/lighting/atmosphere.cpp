module;

#include <VexMacros.h>

module feather.volcano_renderer;

import :compute_utils;

namespace feather {
namespace atmosphere {

vex::Texture build_transmittance_lut(RenderContext& rc, const RenderAtmosphere& atmosphere)
{
	VEX_GPU_SCOPED_EVENT(rc.ctx, "build_transmittance_lut");

	vex::Texture transmittance_lut_texture = rc.gfx.CreateTexture(vex::TextureDesc::CreateTexture2DDesc(
		"Transmittance_LUT",
		vex::TextureFormat::RGBA16_FLOAT,
		256, 64, 1,
		vex::TextureUsage::ShaderRead | vex::TextureUsage::ShaderReadWrite
	));

	vex::TextureBinding transmittance_lut_binding{
		.texture = transmittance_lut_texture,
		.usage = vex::TextureBindingUsage::ShaderReadWrite
	};

	struct ShaderUniforms
	{
		Vector2 atmosphere_range = Vector2{ atmosphere.ground_height, atmosphere.top_atmosphere_height };
		Vector2ui texture_size = { transmittance_lut_texture.desc.width, transmittance_lut_texture.desc.height };
		vex::BindlessHandle transmittance_lut_handle = rc.gfx.GetBindlessHandle(transmittance_lut_binding);
	} uniforms{};

	std::array<u32, 3> thread_per_group{ 16, 16, 1 };

	rc.ctx.Dispatch(
		rc.sc.GetShaderView({
			.filepath = FileSystem::get()->to_disk_path("engine://shaders/sky/transmittance_lut.hlsl").string(),
			.entryPoint = "build_transmittance_lut",
			.type = vex::ShaderType::ComputeShader,
			.defines = {
				{ "NUM_THREAD_X", std::to_string(thread_per_group[0])},
				{ "NUM_THREAD_Y", std::to_string(thread_per_group[1])},
			}
		}),
		vex::ConstantBinding(uniforms),
		{ transmittance_lut_binding },
		get_dispatch_from_texture_size({ transmittance_lut_texture.desc.width, transmittance_lut_texture.desc.height, 1 }, thread_per_group)
	);

	rc.ctx.Barrier(transmittance_lut_texture, vex::RHIBarrierAccess::ShaderRead);

	return transmittance_lut_texture;
}

vex::Texture build_sky_view_lut(RenderContext& rc)
{
	VEX_GPU_SCOPED_EVENT(rc.ctx, "build_sky_view_lut");

	vex::Texture sky_view_lut_texture = rc.gfx.CreateTexture(vex::TextureDesc::CreateTexture2DDesc(
			"SkyView_LUT",
			vex::TextureFormat::RGBA16_FLOAT,
			256, 64, 1,
			vex::TextureUsage::ShaderRead | vex::TextureUsage::ShaderReadWrite
		));

	vex::TextureBinding sky_view_lut_binding{
		.texture = sky_view_lut_texture,
		.usage = vex::TextureBindingUsage::ShaderReadWrite
	};

	struct ShaderUniforms
	{
		vex::BindlessHandle sky_view_lut_handle = rc.gfx.GetBindlessHandle(sky_view_lut_binding);
		vex::BindlessHandle scene_buffer_handle = rc.gfx.GetBindlessHandle(rc.r.scene_buffer.get_cbv());
		Vector2ui size = { sky_view_lut_texture.desc.width, sky_view_lut_texture.desc.height };
	} uniforms{};

	std::array<u32, 3> thread_per_group{ 16, 16, 1 };

	rc.ctx.Dispatch(
		rc.sc.GetShaderView({
			.filepath = FileSystem::get()->to_disk_path("engine://shaders/sky/sky_view_lut.hlsl").string(),
			.entryPoint = "BuildSkyViewLUT",
			.type = vex::ShaderType::ComputeShader,
			.defines = {
				{ "NUM_THREAD_X", std::to_string(thread_per_group[0])},
				{ "NUM_THREAD_Y", std::to_string(thread_per_group[1])},
			}
		}),
		vex::ConstantBinding(uniforms),
		{ sky_view_lut_binding },
		get_dispatch_from_texture_size({ sky_view_lut_texture.desc.width, sky_view_lut_texture.desc.height, 1 }, thread_per_group)
	);
	return sky_view_lut_texture;
}

vex::Texture build_aerial_perspective_lut(RenderContext& rc)
{
	VEX_GPU_SCOPED_EVENT(rc.ctx, "build_aerial_perspective_lut");
	return {};
}

}
}