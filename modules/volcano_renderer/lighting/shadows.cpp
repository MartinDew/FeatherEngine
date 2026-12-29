module;

#include <VexMacros.h>

module feather.volcano_renderer;

import :primitive_draw_iterface;
import feather.rendering;
import :resource_helpers;

namespace feather {

void Shadows::cache_shadow_map(RenderContext& rc, RenderLight& render_light, u32 light_id)
{
	switch (render_light.type)
	{
	case LightType::Directional:
		return texture_helpers::cache_texture(rc.gfx, *render_light.shadow_map, vex::TextureDesc::CreateTexture2DArrayDesc(
			std::format("directional shadow map (light:{})", light_id),
			vex::TextureFormat::D32_FLOAT, 1028, 1028, cascade_count, 1,
			vex::TextureUsage::DepthStencil | vex::TextureUsage::ShaderRead
		));
	case LightType::Spot:
		return texture_helpers::cache_texture(rc.gfx, *render_light.shadow_map, vex::TextureDesc::CreateTexture2DDesc(
			std::format("spot shadow map (light:{})", light_id),
			vex::TextureFormat::D32_FLOAT, 2048, 2048, 1,
			vex::TextureUsage::DepthStencil | vex::TextureUsage::ShaderRead
		));
	case LightType::Point:
		return texture_helpers::cache_texture(rc.gfx, *render_light.shadow_map, vex::TextureDesc::CreateTextureCubeDesc(
			std::format("spot shadow map (light:{})", light_id),
			vex::TextureFormat::D32_FLOAT, 1028, 1,
			vex::TextureUsage::DepthStencil | vex::TextureUsage::ShaderRead
		));
	default:
		fassert(false);
		std::unreachable();
	}
}

void Shadows::draw_shadow_maps(RenderContext& rc, const RenderScene& render_scene)
{
	auto draw_entities_shadow = [&](const vex::DepthStencilBinding& dsv, const Matrix& view_proj_matrix)
	{
		VEX_GPU_SCOPED_EVENT(rc.ctx, "entity_shadow_draws")

		rc.ctx.SetViewport(0, 0, dsv.texture.desc.width, dsv.texture.desc.height);
		rc.ctx.SetScissor(0, 0, dsv.texture.desc.width, dsv.texture.desc.height);

		const auto& entities = render_scene.get_entities();
		for (u32 object_id = 0; object_id < entities.size(); ++object_id)
		{
			const RenderScene::EntityRender& entity = entities[object_id];

			struct PassUniforms
			{
				vex::BindlessHandle scene_buffer_handle;
				u32 object_id;
				u32 mesh_id;
				Matrix view_proj_matrix;
			};

			const u32 mesh_id = rc.r._registered_meshes.at(entity.triangle_mesh.get());
			const RenderMesh& mesh = rc.r._meshes[mesh_id];

			primitive_draw_interface::draw_mesh(rc,
				{},
				dsv,
				primitive_draw_interface::GeometrySource { .indexBuffer = { .buffer = *mesh.index_buffer } },
				vex::ShaderKey{
					.filepath = FileSystem::get()->to_disk_path("engine://shaders/shadows/shadow_depth.hlsl").string(),
					.entryPoint = "VSMain",
					.type = vex::ShaderType::VertexShader
				},
				primitive_draw_interface::ElementRange{ .start_element = mesh.start_element, .element_count = mesh.element_count },
				vex::ConstantBinding{PassUniforms{
					.scene_buffer_handle = rc.gfx.GetBindlessHandle(rc.r.scene_buffer.get_cbv()),
					.object_id = object_id,
					.mesh_id = mesh_id,
					.view_proj_matrix = view_proj_matrix
				}},
				{}
			);
		}
	};

	VEX_GPU_SCOPED_EVENT(rc.ctx, "draw_shadows")
	for (RenderLight& light : rc.r._lights)
	{
		if (!light.shadow_map.is_valid())
			return;

		switch (light.type) {
		case LightType::Point:
			{
				VEX_GPU_SCOPED_EVENT(rc.ctx, "point")
				for (u8 face_id = 0; face_id < 6; face_id++)
				{
				Matrix face_view_proj = Matrix::identity;
				draw_entities_shadow(light.shadow_map.get_dsv(face_id), face_view_proj);
				}
			}
			break;
		case LightType::Spot:
			{
				VEX_GPU_SCOPED_EVENT(rc.ctx, "spot")
				Matrix spot_view_proj = Matrix::identity;
				draw_entities_shadow(light.shadow_map.get_dsv(), spot_view_proj);
			}
			break;
		case LightType::Directional:
			{
				VEX_GPU_SCOPED_EVENT(rc.ctx, "directional")
				for (int cascade_id = 0; cascade_id < cascade_count; cascade_id++)
				{
					Matrix cascade_view_proj = Matrix::identity;
					draw_entities_shadow(light.shadow_map.get_dsv(cascade_id), cascade_view_proj);
				}
			}
			break;
		}
	}
}

}