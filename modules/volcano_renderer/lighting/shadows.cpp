module;

#pragma optimize("", off)
#include <VexMacros.h>

module feather.volcano_renderer;

import :primitive_draw_iterface;
import feather.rendering;
import :resource_helpers;

namespace feather {

namespace {
Matrix _transform_to_view_matrix(const Transform& transform)
{
	const Quaternion inv_rot = transform.rotation.conjugate();
	const Vector3 inv_pos = inv_rot * -transform.position;
	return Matrix::from_transform(inv_pos, inv_rot, Vector3::one);
}
}

void Shadows::_draw_entities_shadow(RenderContext& rc, const RenderScene& render_scene, const vex::DepthStencilBinding& dsv, const Matrix& view_proj_matrix)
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

void Shadows::register_lights(RenderContext& rc, std::span<RenderLight*> lights)
{
	std::vector<RenderLight*> directional_lights;
	std::vector<RenderLight*> spot_lights;
	std::vector<RenderLight*> point_lights;

	for (auto& light : lights)
	{
		switch (light->type)
		{
		case LightType::Directional: directional_lights.push_back(light); break;
		case LightType::Point: point_lights.push_back(light); break;
		case LightType::Spot: spot_lights.push_back(light); break;
		}
	}

	_register_point_lights(rc, point_lights);
	_register_directional_lights(rc, directional_lights);
	_register_spot_lights(rc, spot_lights);
}

void Shadows::_register_point_lights(RenderContext& rc, std::span<RenderLight*> lights)
{
	if (lights.empty())
		return;

	point_shadows.resize(lights.size());

	int shadow_id = 0;
	for (auto* light : lights)
	{
		PointShadowData& shadow = point_shadows[shadow_id];

		const Matrix proj_mat = Projection::create_perspective_fov(90, 1, 0.1, light->range).get_matrix();

		auto register_face = [&](int face_id, const Matrix& view)
		{
			Matrix view_proj_x_pos = view * proj_mat;
			shadow.faces[face_id].view_proj_matrix = view_proj_x_pos;
			shadow.faces[face_id].inv_view_proj_matrix = view_proj_x_pos.inverse();
		};

		register_face(0, Matrix::look_at(light->position, light->position + Vector3{ 1, 0, 0 }, Vector3::up));
		register_face(1, Matrix::look_at(light->position, light->position + Vector3{ -1, 0, 0 }, Vector3::up));
		register_face(2, Matrix::look_at(light->position, light->position + Vector3{ 0, 1, 0 }, Vector3::right));
		register_face(3, Matrix::look_at(light->position, light->position + Vector3{ 0, -1, 0 }, Vector3::up));
		register_face(4, Matrix::look_at(light->position, light->position + Vector3{ 0, 0, 1 }, Vector3::up));
		register_face(5, Matrix::look_at(light->position, light->position + Vector3{ 0, 0, -1 }, Vector3::up));

		texture_helpers::cache_texture(rc.gfx, *shadow.shadow_map, vex::TextureDesc::CreateTextureCubeDesc(
			std::format("spot shadow map {}", shadow_id),
			vex::TextureFormat::D32_FLOAT, 1028, 1,
			vex::TextureUsage::DepthStencil | vex::TextureUsage::ShaderRead,
			vex::TextureClearValue{ .depth = 1 }
		));
		light->shadow_info_id = shadow_id;
		shadow_id++;
	}

	buffer_helpers::cache_upload_buffer(rc, *point_shadow_buffer, vex::BufferDesc::CreateGenericBufferDesc("Point Shadow Maps", byte_utils::size_of(point_shadows)), byte_utils::as_bytes(point_shadows));
}

void Shadows::_register_directional_lights(RenderContext& rc, std::span<RenderLight*> lights)
{
	if (lights.empty())
		return;

	directional_shadows.resize(lights.size());

	Projection cam_proj = rc.render_scene->get_camera_projection();
	const Transform cam_transform = rc.render_scene->get_camera_transform();
	const Matrix cam_inv_view = cam_transform.to_matrix_no_scale();

	int shadow_id = 0;
	for (auto* light : lights)
	{
		DirectionalShadowData& shadow = directional_shadows[shadow_id];

		static constexpr float cascade_ratios[cascade_count + 1] = { 0, 0.125, 0.25, 0.5, 1 };
		for (int cascade_id = 0; cascade_id < cascade_count; ++cascade_id)
		{
			const float near = std::max(light->range * cascade_ratios[cascade_id], 0.01f);
			const float far = light->range * cascade_ratios[cascade_id + 1];
			cam_proj.set_near_far_planes(near, far);

			Vector3 cascade_center = cam_transform.position + cam_transform.get_forward_vector() * (near + (far - near) / 2.0f);

			Matrix light_view = Matrix::look_at(cascade_center, cascade_center + light->direction, Vector3::up);
			Matrix view_to_light = cam_inv_view * light_view;

			float max_x = 0;
			float min_x = std::numeric_limits<float>::max();
			float max_y = 0;
			float min_y = std::numeric_limits<float>::max();

			std::array<Vector3, 8> corners = cam_proj.get_frustum_corners();
			for (auto& corner : corners)
			{
				Vector3 light_space_point = view_to_light.transform_point(corner);
				max_x = std::max(light_space_point.x, max_x);
				min_x = std::min(light_space_point.x, min_x);
				max_y = std::max(light_space_point.y, max_y);
				min_y = std::min(light_space_point.y, min_y);
			}

			Matrix light_proj = Matrix::orthographic_off_center(min_x, max_x, min_y, max_y, -10000, 10000);

			// TODO: fix light proj matrices. Something is fucked with them
			shadow.cascades[cascade_id].view_proj_matrix = light_view * light_proj;
			shadow.cascades[cascade_id].inv_view_proj_matrix = shadow.cascades[cascade_id].view_proj_matrix.inverse();
		}

		texture_helpers::cache_texture(rc.gfx, *shadow.shadow_map, vex::TextureDesc::CreateTexture2DArrayDesc(
			std::format("directional shadow map {}", shadow_id),
			vex::TextureFormat::D32_FLOAT, 1028, 1028, cascade_count, 1,
			vex::TextureUsage::DepthStencil | vex::TextureUsage::ShaderRead,
			vex::TextureClearValue{ .depth = 1 }
		));
		light->shadow_info_id = shadow_id;
		shadow_id++;
	}

	buffer_helpers::cache_upload_buffer(rc, *directional_shadow_buffer, vex::BufferDesc::CreateGenericBufferDesc("Directional Shadow Maps", byte_utils::size_of(directional_shadows)), byte_utils::as_bytes(directional_shadows));
}

void Shadows::_register_spot_lights(RenderContext& rc, std::span<RenderLight*> lights)
{
	if (lights.empty())
		return;

	spot_shadows.resize(lights.size());

	int shadow_id = 0;
	for (auto* light : lights)
	{
		SpotShadowData& shadow = spot_shadows[shadow_id];

		const Matrix light_view = Matrix::look_at(light->position, light->position + light->direction, Vector3::up);
		const Matrix light_proj = Projection::create_perspective_fov(light->angle, 1, 0.001, light->range).get_matrix();

		shadow.projection.view_proj_matrix = light_view * light_proj;
		shadow.projection.inv_view_proj_matrix = shadow.projection.view_proj_matrix.inverse();

		texture_helpers::cache_texture(rc.gfx, *shadow.shadow_map, vex::TextureDesc::CreateTexture2DDesc(
			std::format("spot shadow map {}", shadow_id),
			vex::TextureFormat::D32_FLOAT, 2048, 2048, 1,
			vex::TextureUsage::DepthStencil | vex::TextureUsage::ShaderRead,
			vex::TextureClearValue{ .depth = 1 }
		));
		light->shadow_info_id = shadow_id;
		shadow_id++;
	}

	buffer_helpers::cache_upload_buffer(rc, *directional_shadow_buffer, vex::BufferDesc::CreateGenericBufferDesc("Directional Shadow Maps", byte_utils::size_of(directional_shadows)), byte_utils::as_bytes(directional_shadows));
}

void Shadows::draw_shadow_maps(RenderContext& rc, const RenderScene& render_scene)
{
	VEX_GPU_SCOPED_EVENT(rc.ctx, "draw_shadows")

	{
		VEX_GPU_SCOPED_EVENT(rc.ctx, "point")
		for (const PointShadowData& point_shadow : point_shadows)
		{
			rc.ctx.ClearTexture(point_shadow.shadow_map->Get());
			for (u8 face_id = 0; face_id < 6; face_id++)
			{
				_draw_entities_shadow(rc, render_scene, point_shadow.shadow_map.get_dsv(face_id), point_shadow.faces[face_id].view_proj_matrix);
			}
		}
	}

	{
		VEX_GPU_SCOPED_EVENT(rc.ctx, "directional")
		for (const DirectionalShadowData& dir_shadow : directional_shadows)
		{
			rc.ctx.ClearTexture(dir_shadow.shadow_map->Get());
			for (int cascade_id = 0; cascade_id < cascade_count; cascade_id++)
			{
				_draw_entities_shadow(rc, render_scene, dir_shadow.shadow_map.get_dsv(cascade_id), dir_shadow.cascades[cascade_id].view_proj_matrix);
			}
		}
	}

	{
		VEX_GPU_SCOPED_EVENT(rc.ctx, "spot")
		for (const SpotShadowData& spot_shadow : spot_shadows)
		{
			rc.ctx.ClearTexture(spot_shadow.shadow_map->Get());
			_draw_entities_shadow(rc, render_scene, spot_shadow.shadow_map.get_dsv(), spot_shadow.projection.view_proj_matrix);
		}
	}
}

}