module feather.volcano_renderer;

import Vex;
import :primitive_draw_interface;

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

		const GeometrySource& geomSource,
		vex::ShaderKey vertexShader,
		const ElementRange& elementRange,

		vex::ConstantBinding constantBinding,
		vex::Span<const vex::ResourceBinding> trackedResources
)
{
	draw_mesh(
		rc,
		renderTargets, depthStencil,
		geomSource, vertexShader, elementRange,
		std::nullopt,
		vex::RasterizerState{},
		OpaqueDepthStencilState,
		vex::ColorBlendState{},
		constantBinding,
		trackedResources);
}

void draw_mesh(
	RenderContext& rc,

	std::span<const vex::RenderTargetBinding> renderTargets,
	const std::optional<vex::DepthStencilBinding>& depthStencil,

	const RenderMesh& render_mesh,
	const RenderMaterial& renderMaterial,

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
		GeometrySource{ .indexBuffer = { .buffer = *render_mesh.index_buffer } },
		std::move(vsKey),
		ElementRange{ .start_element = render_mesh.start_element, .element_count = render_mesh.element_count },
		renderMaterial,
		constantBinding,
		trackedResources);
}

void draw_mesh(
	RenderContext& rc,

	std::span<const vex::RenderTargetBinding> renderTargets,
	const std::optional<vex::DepthStencilBinding>& depthStencil,

	const RenderMesh& render_mesh,

	vex::ConstantBinding constantBinding,
	vex::Span<const vex::ResourceBinding> trackedResources
)
{
	vex::ShaderKey vsKey{
		.filepath = FileSystem::get()->to_disk_path("engine://shaders/mesh_rendering/pbr_material.hlsl").string(),
		.entryPoint = "VSMain",
		.type = vex::ShaderType::VertexShader,
	};

	draw_mesh(rc,
		renderTargets,
		depthStencil,
		GeometrySource{ .indexBuffer = { .buffer = *render_mesh.index_buffer } },
		std::move(vsKey),
		ElementRange{ .start_element = render_mesh.start_element, .element_count = render_mesh.element_count },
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

	const RenderMaterial& render_material,

	vex::ConstantBinding constantBinding,
	vex::Span<const vex::ResourceBinding> trackedResources)
{
	vex::ShaderKey psKey{
		.filepath = FileSystem::get()->to_disk_path("engine://shaders/mesh_rendering/pbr_material.hlsl").string(),
		.entryPoint = "PSMain",
		.type = vex::ShaderType::PixelShader,
	};

	setup_material_defines(render_material, psKey.defines);
	setup_material_defines(render_material, vertexShader.defines);

	draw_mesh(rc,
		renderTargets,
		depthStencil,
		geomSource,
		std::move(vertexShader),
		elementRange,
		psKey,
		get_rasterizer_state_from_material(render_material),
		get_depth_stencil_state_from_material(render_material),
		get_color_blend_state_from_material(render_material),
		constantBinding, trackedResources);
}


}
}