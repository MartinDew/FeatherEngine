module feather.volcano_renderer;

import Vex;
import :primitive_draw_iterface;

namespace feather {
namespace primitive_draw_interface
{

static vex::RasterizerState get_rasterizer_state_from_material(const RenderMaterial& renderMat)
{
	return {
		.polygonMode = renderMat.isWireframe ? vex::PolygonMode::Line : vex::PolygonMode::Fill,
		.cullMode = renderMat.domain == MaterialDomain::Transluscent ? vex::CullMode::None : renderMat.cullMode,
	};
}

static vex::DepthStencilState get_depth_stencil_state_from_material(const RenderMaterial& renderMat)
{
	return renderMat.domain == MaterialDomain::Transluscent
		? TransluscentDepthStencilState
		: OpaqueDepthStencilState;
}

static vex::ColorBlendState get_color_blend_state_from_material(const RenderMaterial& renderMat)
{
	return {
		.attachments {
			{
				.blendEnabled = renderMat.domain == MaterialDomain::Transluscent,
				.srcColorBlendFactor = vex::BlendFactor::SrcAlpha,
				.dstColorBlendFactor = vex::BlendFactor::OneMinusSrcAlpha,
			}
		}
	};
}

static void setup_material_defines(const RenderMaterial& renderMat, std::vector<vex::ShaderDefine>& outDefines)
{
	outDefines.emplace_back("MATERIAL_DOMAIN", std::to_string(std::to_underlying(renderMat.domain)));
}

void draw_mesh(
	RenderContext& rc,

	std::span<const vex::RenderTargetBinding> renderTargets,
	const std::optional<vex::DepthStencilBinding>& depthStencil,

	const GeometrySource& geomSource,
	vex::ShaderKey vertexShader,
	const ElementRange& elementRange,

	std::optional<vex::ShaderKey> pixelShader,
	vex::RasterizerState rasterizerState,
	vex::DepthStencilState depthStencilState,
	vex::ColorBlendState colorBlendState,

	vex::ConstantBinding constantBinding,
	vex::Span<const vex::ResourceBinding> trackedResources
	)
{
	rc.r.modify_shader_defines(vertexShader.defines);
	if (pixelShader)
		rc.r.modify_shader_defines(pixelShader->defines);

	rc.ctx.DrawIndexed(
		vex::DrawDesc{
			.vertexShader = rc.sc.GetShaderView(vertexShader),
			.pixelShader = pixelShader ? std::optional{rc.sc.GetShaderView(*pixelShader)} : std::optional<vex::ShaderView>{},
			.inputAssembly = geomSource.inputAssembly,
			.rasterizerState = rasterizerState,
			.depthStencilState = depthStencilState,
			.colorBlendState = colorBlendState
		},
		vex::DrawIndexedResourceBinding{
			.renderTargets = renderTargets,
			.depthStencil = depthStencil.has_value() ? &*depthStencil : nullptr,
			.indexBuffer = geomSource.indexBuffer
		},
		constantBinding,
		trackedResources,
		elementRange.element_count,
		elementRange.instance_count,
		elementRange.start_element,
		elementRange.start_instance
	);
}

void draw_mesh(
	RenderContext& rc,

	std::span<const vex::RenderTargetBinding> renderTargets,
	const std::optional<vex::DepthStencilBinding>& depthStencil,

	const RenderMesh& renderMesh,

	vex::ConstantBinding constantBinding,
	vex::Span<const vex::ResourceBinding> trackedResources)
{
	vex::ShaderKey vsKey{
		.filepath = FileSystem::get()->to_disk_path("engine://shaders/mesh_rendering/pbr_material.hlsl").string(),
		.entryPoint = "VSMain",
		.type = vex::ShaderType::VertexShader,
	};

	draw_mesh(rc,
		renderTargets,
		depthStencil,
		GeometrySource{ .indexBuffer = { .buffer = *renderMesh.index_buffer } },
		std::move(vsKey),
		renderMesh,
		rc.r.get_registered_material(renderMesh.material.get()),
		constantBinding,
		trackedResources);
}

void draw_mesh(
	RenderContext& rc,

	std::span<const vex::RenderTargetBinding> renderTargets,
	const std::optional<vex::DepthStencilBinding>& depthStencil,

	const GeometrySource& geomSource,
	vex::ShaderKey vertexShader,

	const ElementRange& elementRange,
	const RenderMaterial& renderMaterial,

	vex::ConstantBinding constantBinding,
	vex::Span<const vex::ResourceBinding> trackedResources)
{
	vex::ShaderKey psKey{
		.filepath = FileSystem::get()->to_disk_path("engine://shaders/mesh_rendering/pbr_material.hlsl").string(),
		.entryPoint = "PSMain",
		.type = vex::ShaderType::PixelShader,
	};

	setup_material_defines(renderMaterial, psKey.defines);
	setup_material_defines(renderMaterial, vertexShader.defines);

	draw_mesh(rc,
		renderTargets,
		depthStencil,
		geomSource,
		std::move(vertexShader),
		elementRange,
		psKey,
		get_rasterizer_state_from_material(renderMaterial),
		get_depth_stencil_state_from_material(renderMaterial),
		get_color_blend_state_from_material(renderMaterial),
		constantBinding, trackedResources);
}

void draw_mesh(
	RenderContext& rc,

	std::span<const vex::RenderTargetBinding> renderTargets,
	const std::optional<vex::DepthStencilBinding>& depthStencil,

	const GeometrySource& geomSource,
	vex::ShaderKey vertexShader,

	const RenderMesh& renderMesh,
	const RenderMaterial& renderMaterial,
	vex::ConstantBinding constantBinding,
	vex::Span<const vex::ResourceBinding> trackedResources)
{
	draw_mesh(rc,
		renderTargets,
		depthStencil,
		geomSource,
		std::move(vertexShader),
		ElementRange{ renderMesh.startElement, renderMesh.elementCount },
		renderMaterial,
		constantBinding,
		trackedResources);
}

}
}