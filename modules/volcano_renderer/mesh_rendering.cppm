export module feather.volcano_renderer:primitive_draw_interface;

import std;
import Vex;
import :base_types;

export namespace feather {

struct RenderMaterial;
struct RenderMesh;
struct RenderContext;

namespace primitive_draw_interface
{
    constexpr vex::DepthStencilState OpaqueDepthStencilState{
        .depthTestEnabled = true,
        .depthWriteEnabled = true,
        .depthCompareOp = vex::CompareOp::Less,
    };

    constexpr vex::DepthStencilState TransluscentDepthStencilState{
        .depthTestEnabled = true,
        .depthWriteEnabled = false,
        .depthCompareOp = vex::CompareOp::Less,
    };

    struct GeometrySource
    {
        vex::IndexBufferBinding indexBuffer;
        vex::InputAssembly inputAssembly;
    };

    struct ElementRange
    {
        u32 start_element = 0;
        u32 element_count;

        i32 start_instance = 0;
        u32 instance_count = 1;
    };

    // General purpose function for all mesh draws
    void draw_mesh(
        RenderContext& rc,

        // The "Where"
        std::span<const vex::RenderTargetBinding> renderTargets,
        const std::optional<vex::DepthStencilBinding>& depthStencil,

        // The "What"
        const GeometrySource& geometryInput,
        vex::ShaderKey vertexShader,
        const ElementRange& elementRange,

        // The "How"
        std::optional<vex::ShaderKey> pixelShader,
        vex::RasterizerState rasterizerState,
        vex::DepthStencilState depthStencilState,
        vex::ColorBlendState colorBlendState,

        // Per draw resources
        vex::ConstantBinding constantBinding,
        vex::Span<const vex::ResourceBinding> trackedResources
    );

	void draw_mesh(
		RenderContext& rc,

		std::span<const vex::RenderTargetBinding> renderTargets,
		const std::optional<vex::DepthStencilBinding>& depthStencil,

		const GeometrySource& geomSource,
		vex::ShaderKey vertexShader,
		const ElementRange& elementRange,

		vex::ConstantBinding constantBinding,
		vex::Span<const vex::ResourceBinding> trackedResources
	);


    void draw_mesh(
        RenderContext& rc,

        std::span<const vex::RenderTargetBinding> renderTargets,
        const std::optional<vex::DepthStencilBinding>& depthStencil,

        const GeometrySource& geomSource,
        vex::ShaderKey vertexShader,
        const ElementRange& elementRange,

        const RenderMaterial& render_material,

        vex::ConstantBinding constantBinding,
        vex::Span<const vex::ResourceBinding> trackedResources
    );

    void draw_mesh(
        RenderContext& rc,

        std::span<const vex::RenderTargetBinding> renderTargets,
        const std::optional<vex::DepthStencilBinding>& depthStencil,

        const RenderMesh& render_mesh,
        const RenderMaterial& renderMaterial,

        vex::ConstantBinding constantBinding,
        vex::Span<const vex::ResourceBinding> trackedResources
    );

	void draw_mesh(
		RenderContext& rc,

		std::span<const vex::RenderTargetBinding> renderTargets,
		const std::optional<vex::DepthStencilBinding>& depthStencil,

		const RenderMesh& render_mesh,

		vex::ConstantBinding constantBinding,
		vex::Span<const vex::ResourceBinding> trackedResources
	);
}

}
