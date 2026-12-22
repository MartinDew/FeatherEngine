module;

#include <VexMacros.h>

module feather.volcano_renderer;
import Vex;

import :renderer;
import :render_context;
import :scene_definitions;
import :resource_helpers;
import :byte_utils;
import :compute_utils;
import :vex_helpers;

namespace feather {
namespace image_based_lighting {

vex::Texture generate_mips_for_texture(RenderContext &rc, const vex::Texture& texture, std::optional<vex::u16> mips = {})
{
	VEX_GPU_SCOPED_EVENT(rc.ctx, "generate_mips_for_texture");

	vex::TextureDesc mippedDesc = texture.desc;
	auto allMips = 1 + std::floor(std::log2(std::max(texture.desc.width, texture.desc.height)));
	mippedDesc.name = std::format("{}_Mipped", mippedDesc.name);
	mippedDesc.mips = mips ? *mips : allMips;
	vex::Texture mippedTexture = rc.gfx.CreateTexture(mippedDesc);

	rc.ctx.Copy(texture, mippedTexture, vex::TextureCopyDesc{
		.srcRegion = vex::TextureRegion::SingleMip(0),
		.dstRegion = vex::TextureRegion::SingleMip(0),
	});

	rc.ctx.GenerateMips(vex::TextureBinding{
		.texture = mippedTexture,
	});

	return mippedTexture;
}

vex::Texture build_environment_map_from_sky(RenderContext& rc, const RenderEnvironment& environment, u32 size)
{
	VEX_GPU_SCOPED_EVENT(rc.ctx, "build_environment_map_from_sky");

	auto allMips = 1 + std::floor(std::log2(size));

	vex::Texture environmentMap = rc.gfx.CreateTexture(vex::TextureDesc::CreateTextureCubeDesc(
		"EnvironmentMap",
		vex::TextureFormat::RG11B10_FLOAT,
		size, allMips,
		vex::TextureUsage::ShaderRead | vex::TextureUsage::ShaderReadWrite
	));
	rc.ctx.Barrier(environmentMap, vex::RHIBarrierAccess::ShaderReadWrite);

	vex::TextureBinding destBinding{ environmentMap, vex::TextureBindingUsage::ShaderReadWrite };

	RenderEnvironment::GPU gpuRenderEnv{
		.skybox_handle = vex_helpers::get_bindless_handle_checked(rc, environment.skybox_texture.get_srv_checked()),
		.atmosphere_buffer_handle = vex_helpers::get_bindless_handle_checked(rc, environment.atmosphere_params_buffer.get_cbv_checked()),
	};

	BufferView<RenderEnvironment::GPU> tempEnvironmentBuffer;
	buffer_helpers::cache_upload_buffer(rc, *tempEnvironmentBuffer, vex::BufferDesc::CreateUniformBufferDesc("Temp Render Environment", byte_utils::size_of(gpuRenderEnv)), byte_utils::as_bytes(gpuRenderEnv));

	struct ShaderUniforms
	{
		vex::BindlessHandle sourceHandle = rc.gfx.GetBindlessHandle(tempEnvironmentBuffer.get_cbv());
		vex::BindlessHandle destHandle = rc.gfx.GetBindlessHandle(destBinding);
		u32 texSize = size;
	} uniforms{};

	std::array<u32, 3> threadPerGroup{ 8, 8, 6 };

	rc.ctx.Dispatch(
		rc.sc.GetShaderView({
			.filepath = FileSystem::get()->to_disk_path("engine://shaders/sky/render_sky_to_cubemap.hlsl").string(),
			.entryPoint = "RenderSkyToCubemap",
			.type = vex::ShaderType::ComputeShader,
			.defines = {
				{ "NUM_THREAD_X", std::to_string(threadPerGroup[0])},
				{ "NUM_THREAD_Y", std::to_string(threadPerGroup[1])},
				{ "ENVIRONMENT_TYPE", std::to_string(std::to_underlying(environment.type))}
			}
		}),
		vex::ConstantBinding(uniforms),
		{ destBinding },
		get_dispatch_from_texture_size({ size, size, 6 }, threadPerGroup)
	);

	rc.ctx.GenerateMips(destBinding);

	rc.deleteAfterSubmit.emplace_back(tempEnvironmentBuffer);

	return environmentMap;
}

vex::Texture build_prefiltered_env_map(RenderContext &rc, const vex::Texture& environmentMap)
{
	VEX_GPU_SCOPED_EVENT(rc.ctx, "build_prefiltered_env_map")

	auto allMips = 1 + std::floor(std::log2(environmentMap.desc.width));

	vex::Texture prefilteredEnvMap = rc.gfx.CreateTexture(vex::TextureDesc::CreateTextureCubeDesc(
		"PrefilteredEnvMap",
		vex::TextureFormat::RG11B10_FLOAT,
		environmentMap.desc.width,
		static_cast<vex::u16>(allMips),
		vex::TextureUsage::ShaderRead | vex::TextureUsage::ShaderReadWrite
	));

	vex::TextureBinding sourceBinding {
		.texture = environmentMap,
		.usage = vex::TextureBindingUsage::ShaderRead
	};

	struct ShaderUniforms
	{
		vex::BindlessHandle sourceHandle = rc.gfx.GetBindlessHandle(sourceBinding);
		vex::BindlessHandle destHandle;
		u32 textureSize{};
		u32 sourceTextureSize = environmentMap.desc.width;
		float roughness{};
	};

	std::array<u32, 3> threadPerGroup{ 8, 8, 6 };

	for (vex::u16 i = 0; i < allMips; ++i)
	{
		vex::TextureBinding destBinding = {
			.texture = prefilteredEnvMap,
			.usage = vex::TextureBindingUsage::ShaderReadWrite,
			.subresource = vex::TextureSubresource{ i, 1 }
		};

		u32 size = std::max(environmentMap.desc.width >> i, 1u);

		ShaderUniforms uniforms{
			.destHandle = rc.gfx.GetBindlessHandle(destBinding),
			.textureSize = size,
			.roughness = static_cast<float>(i) / static_cast<float>(allMips),
		};

		rc.ctx.Dispatch(
			rc.sc.GetShaderView({
				.filepath = FileSystem::get()->to_disk_path("engine://shaders/ibl/prefiltered_env_map.hlsl").string(),
				.entryPoint = "GeneratePrefilteredEnvironmentMap",
				.type = vex::ShaderType::ComputeShader,
				.defines = {
					{ "NUM_SAMPLES", "1024" },
					{ "NUM_THREAD_X", std::to_string(threadPerGroup[0])},
					{ "NUM_THREAD_Y", std::to_string(threadPerGroup[1])},
				}
			}),
			vex::ConstantBinding(uniforms),
			{ destBinding },
			get_dispatch_from_texture_size({ size, size, 6 }, threadPerGroup)
		);
	}

	rc.ctx.Barrier(prefilteredEnvMap, vex::RHIBarrierAccess::ShaderRead);

	return prefilteredEnvMap;
}

vex::Texture build_brdf_lut(RenderContext &rc)
{
	VEX_GPU_SCOPED_EVENT(rc.ctx, "build_brdf_lut")

	vex::Texture BRDFLUTTexture = rc.gfx.CreateTexture(vex::TextureDesc::CreateTexture2DDesc(
		"BRDF_LUT",
		vex::TextureFormat::RG16_FLOAT,
		128, 128, 1,
		vex::TextureUsage::ShaderRead | vex::TextureUsage::ShaderReadWrite
	));

	vex::TextureBinding brdfLUTBinding{
		.texture = BRDFLUTTexture,
		.usage = vex::TextureBindingUsage::ShaderReadWrite
	};

	struct ShaderUniforms
	{
		vex::BindlessHandle brdfLUTHandle = rc.gfx.GetBindlessHandle(brdfLUTBinding);
		u32 textureSize = BRDFLUTTexture.desc.width;
	} uniforms{};

	std::array<u32, 3> threadPerGroup{ 16, 16, 1 };

	rc.ctx.Dispatch(
		rc.sc.GetShaderView({
			.filepath = FileSystem::get()->to_disk_path("engine://shaders/ibl/brdf_lut_generation.hlsl").string(),
			.entryPoint = "generate_brdf_lut",
			.type = vex::ShaderType::ComputeShader,
			.defines = {
				{ "NUM_SAMPLES", "1024" },
				{ "NUM_THREAD_X", std::to_string(threadPerGroup[0])},
				{ "NUM_THREAD_Y", std::to_string(threadPerGroup[1])},
			}
		}),
		vex::ConstantBinding(uniforms),
		{ brdfLUTBinding },
		get_dispatch_from_texture_size({ BRDFLUTTexture.desc.width, BRDFLUTTexture.desc.height, 1 }, threadPerGroup)
	);

	rc.ctx.Barrier(BRDFLUTTexture, vex::RHIBarrierAccess::ShaderRead);

	return BRDFLUTTexture;
}

vex::Texture build_irradiance_map(RenderContext& rc, const vex::Texture& environmentMap)
{
	VEX_GPU_SCOPED_EVENT(rc.ctx, "build_irradiance_map")

	vex::Texture irradianceMap = rc.gfx.CreateTexture(vex::TextureDesc::CreateTextureCubeDesc(
		"IrradianceMap",
		vex::TextureFormat::RG11B10_FLOAT,
		64, 1,
		vex::TextureUsage::ShaderRead | vex::TextureUsage::ShaderReadWrite
	));

	vex::TextureBinding sourceBinding{
		.texture = environmentMap,
		.usage = vex::TextureBindingUsage::ShaderRead
	};

	vex::TextureBinding destBinding{
		.texture = irradianceMap,
		.usage = vex::TextureBindingUsage::ShaderReadWrite
	};

	struct ShaderUniforms
	{
		vex::BindlessHandle sourceHandle = rc.gfx.GetBindlessHandle(sourceBinding);
		vex::BindlessHandle destHandle = rc.gfx.GetBindlessHandle(destBinding);
		u32 textureSize = irradianceMap.desc.width;
	} uniforms{};

	std::array<u32, 3> threadPerGroup{ 8, 8, 6 };

	rc.ctx.Dispatch(
		rc.sc.GetShaderView({
			.filepath = FileSystem::get()->to_disk_path("engine://shaders/ibl/irradiance_map.hlsl").string(),
			.entryPoint = "GeneratedIrradianceMap",
			.type = vex::ShaderType::ComputeShader,
			.defines = {
				{ "NUM_THREAD_X", std::to_string(threadPerGroup[0])},
				{ "NUM_THREAD_Y", std::to_string(threadPerGroup[1])},
			}
		}),
		vex::ConstantBinding(uniforms),
		{ destBinding },
		get_dispatch_from_texture_size({ uniforms.textureSize, uniforms.textureSize, 6 }, threadPerGroup)
	);

	rc.ctx.Barrier(irradianceMap, vex::RHIBarrierAccess::ShaderRead);

	return irradianceMap;
}

void compute_radiance_sh(RenderContext& rc, const vex::Texture& environment_map, const BufferView<SHColor>& shBuffer, u32 shIndex)
{
	VEX_GPU_SCOPED_EVENT(rc.ctx, "compute_radiance_sh")

	vex::TextureBinding source_binding{
		.texture = environment_map,
		.usage = vex::TextureBindingUsage::ShaderRead
	};

	// Returns a binding with usage = vex::BufferBindingUsage::ShaderReadWrite
	auto shBufferBinding = shBuffer.get_uav();

	struct ShaderUniforms
	{
		vex::BindlessHandle sourceHandle = rc.gfx.GetBindlessHandle(source_binding);
		vex::BindlessHandle destHandle = rc.gfx.GetBindlessHandle(shBufferBinding);
		u32 shId = shIndex;
	} uniforms{};

	rc.ctx.Dispatch(
		rc.sc.GetShaderView({
			.filepath = FileSystem::get()->to_disk_path("engine://shaders/ibl/irradiance_sh.hlsl").string(),
			.entryPoint = "GeneratedIrradianceSH",
			.type = vex::ShaderType::ComputeShader,
		}),
		vex::ConstantBinding(uniforms),
		{ source_binding, shBufferBinding },
		{ 1, 1, 1 }
	);
}

}
}

