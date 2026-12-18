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
namespace IBL {

vex::Texture GenerateMipsForTexture(RenderContext &rc, const vex::Texture& texture, std::optional<vex::u16> mips = {})
{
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

vex::Texture BuildEnvironmentMapFromSky(RenderContext& rc, const RenderEnvironment& environment, u32 size)
{
	VEX_GPU_SCOPED_EVENT(rc.ctx, "Environment Map");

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
		.skyboxHandle = vex_helpers::GetBindlessHandleChecked(rc, environment.skyboxTexture.GetSRVChecked()),
		.atmosphereBufferHandle = vex_helpers::GetBindlessHandleChecked(rc, environment.atmosphereParamsBuffer.GetCBVChecked()),
	};

	BufferView<RenderEnvironment::GPU> tempEnvironmentBuffer;
	CacheUploadBuffer(rc, *tempEnvironmentBuffer, vex::BufferDesc::CreateUniformBufferDesc("Temp Render Environment", SizeOf(gpuRenderEnv)), AsBytes(gpuRenderEnv));

	struct ShaderUniforms
	{
		vex::BindlessHandle sourceHandle = rc.gfx.GetBindlessHandle(tempEnvironmentBuffer.GetCBV());
		vex::BindlessHandle destHandle = rc.gfx.GetBindlessHandle(destBinding);
		u32 texSize = size;
	} uniforms{};

	std::array<u32, 3> threadPerGroup{ 8, 8, 6 };

	rc.ctx.Dispatch(
		rc.sc.GetShaderView({
			.filepath = FileSystem::get()->to_disk_path("engine://shaders/RenderSkyToCubemap.hlsl").string(),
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
		GetDispatchFromTextureSize({ size, size, 6 }, threadPerGroup)
	);

	rc.ctx.GenerateMips(destBinding);

	rc.deleteAfterSubmit.emplace_back(tempEnvironmentBuffer);

	return environmentMap;
}

vex::Texture BuildPrefilteredEnvMap(RenderContext &rc, const vex::Texture& environmentMap)
{
	VEX_GPU_SCOPED_EVENT(rc.ctx, "Prefiltered Env Map")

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
				.filepath = FileSystem::get()->to_disk_path("engine://shaders/IBL/PrefilteredEnvMap.hlsl").string(),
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
			GetDispatchFromTextureSize({ size, size, 6 }, threadPerGroup)
		);
	}

	return prefilteredEnvMap;
}

vex::Texture build_brdf_lut(RenderContext &rc)
{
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
			.filepath = FileSystem::get()->to_disk_path("engine://shaders/IBL/brdf_lut_generation.hlsl").string(),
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
		GetDispatchFromTextureSize({ BRDFLUTTexture.desc.width, BRDFLUTTexture.desc.height, 1 }, threadPerGroup)
	);

	return BRDFLUTTexture;
}

vex::Texture BuildIrradianceMap(RenderContext& rc, const vex::Texture& environmentMap)
{
	VEX_GPU_SCOPED_EVENT(rc.ctx, "Irradiance Map")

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
			.filepath = FileSystem::get()->to_disk_path("engine://shaders/IBL/IrradianceMap.hlsl").string(),
			.entryPoint = "GeneratedIrradianceMap",
			.type = vex::ShaderType::ComputeShader,
			.defines = {
				{ "NUM_THREAD_X", std::to_string(threadPerGroup[0])},
				{ "NUM_THREAD_Y", std::to_string(threadPerGroup[1])},
			}
		}),
		vex::ConstantBinding(uniforms),
		{ destBinding },
		GetDispatchFromTextureSize({ uniforms.textureSize, uniforms.textureSize, 6 }, threadPerGroup)
	);

	return irradianceMap;
}

void ComputeRadianceSH(RenderContext &rc, const vex::Texture& environmentMap, const BufferView<SHColor>& shBuffer, u32 shIndex)
{
	VEX_GPU_SCOPED_EVENT(rc.ctx, "Irradiance Map SH")

	vex::TextureBinding sourceBinding{
		.texture = environmentMap,
		.usage = vex::TextureBindingUsage::ShaderRead
	};

	// Returns a binding with usage = vex::BufferBindingUsage::ShaderReadWrite
	auto shBufferBinding = shBuffer.GetUAV();

	struct ShaderUniforms
	{
		vex::BindlessHandle sourceHandle = rc.gfx.GetBindlessHandle(sourceBinding);
		vex::BindlessHandle destHandle = rc.gfx.GetBindlessHandle(shBufferBinding);
		u32 shId = shIndex;
	} uniforms{};

	rc.ctx.Dispatch(
		rc.sc.GetShaderView({
			.filepath = FileSystem::get()->to_disk_path("engine://shaders/IBL/IrradianceSH.hlsl").string(),
			.entryPoint = "GeneratedIrradianceSH",
			.type = vex::ShaderType::ComputeShader,
		}),
		vex::ConstantBinding(uniforms),
		{ sourceBinding, shBufferBinding },
		{ 1, 1, 1 }
	);
}

}
}

