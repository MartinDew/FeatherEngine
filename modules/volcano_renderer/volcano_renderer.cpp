module;

#include <VexMacros.h>

module feather.volcano_renderer;
import :window;
import :image_based_lighting;
import :resource_helpers;
import :atmosphere;
import :vex_helpers;
import :environment;
import :primitive_draw_interface;
import :compute_utils;

namespace feather {

namespace
{

constexpr Setting<bool> gpu_validation_setting{"volcano_renderer/gpu_validation"};

constexpr std::array samplers{
	vex::StaticTextureSampler::CreateSampler(vex::FilterMode::Linear, vex::AddressMode::Wrap),
	vex::StaticTextureSampler::CreateSampler(vex::FilterMode::Point, vex::AddressMode::Clamp),
	[] {
		vex::StaticTextureSampler s;
		s.minFilter = vex::FilterMode::Linear;
		s.magFilter = vex::FilterMode::Linear;
		s.addressU = vex::AddressMode::Clamp;
		s.addressV = vex::AddressMode::Clamp;
		s.compareOp = vex::CompareOp::GreaterEqual;
		return s;
	}(),
};

Matrix _transform_to_view_matrix(const Transform& transform)
{
	const Quaternion inv_rot = transform.rotation.conjugate();
	const Vector3 inv_pos = inv_rot * -transform.position;
	return Matrix::from_transform(inv_pos, inv_rot, Vector3::one);
}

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

template<class T>
vex::BindlessHandle _upload_dirty_list_content(RenderContext& rc, DirtyFreeList<T>& dirty_list, BufferView<typename T::GPU>& dest_buffer, const char* name, const std::function<typename T::GPU(const T&)>& to_gpu_func)
{
	using GPU = T::GPU;

	buffer_helpers::cache_buffer(rc.gfx, *dest_buffer, vex::BufferDesc::CreateGenericBufferDesc(name, sizeof(GPU) * std::max(dirty_list.MaxAllocatedValue(), 1u)));

	auto dirty_indices = dirty_list.GetDirtyIndices();
	if (dirty_indices.empty())
		return rc.gfx.GetBindlessHandle(dest_buffer.get_srv());

	std::vector<GPU> gpu_list;

	u32 base_index = *dirty_indices.begin();
	u32 next_index = base_index + 1;

	gpu_list.push_back(to_gpu_func(dirty_list[base_index]));
	for (auto it = std::next(dirty_indices.begin()); it != dirty_indices.end(); ++it)
	{
		if (next_index != *it)
		{
			rc.ctx.EnqueueDataUpload(dest_buffer, byte_utils::as_bytes(gpu_list), vex::BufferRegion{
				.byteOffset = sizeof(GPU) * base_index,
				.byteSize = byte_utils::size_of(gpu_list),
			});

			base_index = *it;
			next_index = base_index;
			gpu_list.clear();
		}

		gpu_list.push_back(to_gpu_func(dirty_list[*it]));
		++next_index;
	}

	if (!gpu_list.empty())
	{
		rc.ctx.EnqueueDataUpload(dest_buffer, byte_utils::as_bytes(gpu_list), vex::BufferRegion{
			.byteOffset = sizeof(GPU) * base_index,
			.byteSize = byte_utils::size_of(gpu_list),
		});
	}

	dirty_list.ClearDirtyList();

	return rc.gfx.GetBindlessHandle(dest_buffer.get_srv());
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

	_environment.init(rc);

	_register_material(rc, &default_material);
	_register_texture(rc, &default_texture, "Default Texture", false);

	_submit_context(std::move(rc));
}

void VolcanoRenderer::render_scene(RenderScene capture)
{
	RenderContext rc = _create_render_context();
	rc.render_scene = &capture;

	_upload_gpu_scene(rc, capture);

	_shadows.draw_shadow_maps(rc, capture);

	_resize_frame_buffers(rc);

	_render_frame(rc, capture);

	texture_helpers::shader_texture_copy(rc, scene_color, _gfx.GetCurrentPresentTexture());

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
	VEX_GPU_SCOPED_EVENT(rc.ctx, "upload_gpu_scene");

	const vex::BindlessHandle view_buffer_handle = _update_view(rc, render_scene.get_camera_transform(), render_scene.get_camera_projection());
	const vex::BindlessHandle environment_buffer_handle = _environment.update(rc, render_scene.get_environment());
	const vex::BindlessHandle material_buffer_handle = _update_materials(rc, render_scene);
	const vex::BindlessHandle mesh_buffer_handle = _update_meshes(rc, render_scene);
	const vex::BindlessHandle entities_buffer_handle = _update_entities(rc, render_scene);
	const vex::BindlessHandle lights_handle = _update_lights(rc, render_scene);

	RenderGPUScene::GPU gpu_scene{
		.point_shadow_buffer_handle = vex_helpers::get_bindless_handle_checked(rc, _shadows.point_shadow_buffer.get_srv_checked()),
		.directional_shadow_buffer_handle = vex_helpers::get_bindless_handle_checked(rc, _shadows.directional_shadow_buffer.get_srv_checked()),
		.spot_shadow_buffer_handle = vex_helpers::get_bindless_handle_checked(rc, _shadows.spot_shadow_buffer.get_srv_checked()),
		.light_buffer_handle = lights_handle,
		.light_count = lights_buffer.get_element_count(),
		.materials_buffer_handle = material_buffer_handle,
		.mesh_buffer_handle = mesh_buffer_handle,
		.entity_buffer_handle = entities_buffer_handle,
		.environment_buffer_handle = environment_buffer_handle,
		.view_buffer_handle = view_buffer_handle,
	};
	buffer_helpers::cache_upload_buffer(rc, *scene_buffer, vex::BufferDesc::CreateUniformBufferDesc("GPU Scene", byte_utils::size_of(gpu_scene)), byte_utils::as_bytes(gpu_scene));
}

void VolcanoRenderer::_render_frame(RenderContext& rc, const RenderScene& render_scene)
{
	VEX_GPU_SCOPED_EVENT(rc.ctx, "render_frame");

	rc.ctx.SetScissor(0, 0, rc.r.scene_color->desc.width, rc.r.scene_color->desc.height);
	rc.ctx.SetViewport(0, 0, rc.r.scene_color->desc.width, rc.r.scene_color->desc.height);

	_draw_entities(rc, render_scene);

	_environment.render(rc);

	_tonemap_pass(rc);

	_debug_manager.draw(rc);
}

void VolcanoRenderer::_draw_entities(RenderContext& rc, const RenderScene& render_scene)
{
	const auto& entities = render_scene.get_entities();
	for (u32 object_id = 0; object_id < entities.size(); ++object_id)
	{
		const RenderScene::EntityRender& entity = entities[object_id];

		const u32 mesh_id = _registered_meshes.at(entity.triangle_mesh.get());
		const u32 material_id = _get_material_id(entity.material.get());

		struct PassUniforms
		{
			vex::BindlessHandle sceneBufferHandle;
			u32 object_id;
			u32 mesh_id;
			u32 material_id;
		};

		primitive_draw_interface::draw_mesh(
			rc,
			{ { scene_color.get_rtv() } },
			scene_depth.get_dsv(),
			_meshes[mesh_id],
			_materials[material_id],
			vex::ConstantBinding{PassUniforms{
				.sceneBufferHandle = rc.gfx.GetBindlessHandle(scene_buffer.get_cbv()),
				.object_id = object_id,
				.mesh_id = mesh_id,
				.material_id = material_id
			}},
			{}
		);
	}
}

void VolcanoRenderer::_tonemap_pass(RenderContext& rc)
{
	VEX_GPU_SCOPED_EVENT(rc.ctx, "tonemap_pass");

	vex::TextureBinding scene_color_binding = scene_color.get_uav();

	rc.ctx.Dispatch(
		rc.sc.GetShaderView({
			.filepath = FileSystem::get()->to_disk_path("engine://shaders/post_process/tone_mapping.hlsl").string(),
			.entryPoint = "CSMain",
			.type = vex::ShaderType::ComputeShader,
			.defines = {
				{ "TONEMAPPING_TYPE", "TONEMAPPING_TYPE_ACES" }
			}
		}),
		vex::ConstantBinding(rc.gfx.GetBindlessHandle(scene_color_binding)),
		{ scene_color_binding },
		get_dispatch_from_texture_size({ scene_color->desc.width, scene_color->desc.height, 1 }, { 8, 8, 1})
	);
}

void VolcanoRenderer::_resize_frame_buffers(RenderContext& rc)
{
	texture_helpers::cache_texture(_gfx, *scene_color, vex::TextureDesc::CreateTexture2DDesc(
		"Scene Color",
		vex::TextureFormat::RG11B10_FLOAT,
		_window->properties.width,
		_window->properties.height,
		1,
		vex::TextureUsage::ShaderRead | vex::TextureUsage::ShaderReadWrite | vex::TextureUsage::RenderTarget,
		vex::TextureClearValue{ .color{ 0, 0, 0, 1 } }
	));

	texture_helpers::cache_texture(_gfx, *scene_depth, vex::TextureDesc::CreateTexture2DDesc(
		"Scene Depth",
		vex::TextureFormat::D32_FLOAT,
		_window->properties.width,
		_window->properties.height,
		1,
		vex::TextureUsage::ShaderRead | vex::TextureUsage::DepthStencil,
		vex::TextureClearValue{ .depth = 1 }
	));

	rc.ctx.ClearTexture(scene_color);
	rc.ctx.ClearTexture(scene_depth);
}

vex::BindlessHandle VolcanoRenderer::_update_view(RenderContext& rc, const Transform& view_transform, const Projection& view_projection)
{
	Matrix view_matrix = _transform_to_view_matrix(view_transform);
	Matrix projection_matrix = view_projection.get_matrix();
	Matrix view_projection_matrix = view_matrix * projection_matrix;

	_view = RenderView::GPU{
		.viewMatrix = view_matrix,
		.invViewMatrix = view_matrix.inverse(),
		.projMatrix = projection_matrix,
		.invProjMatrix = projection_matrix.inverse(),
		.viewProjMatrix = view_projection_matrix,
		.invViewProjMatrix = view_projection_matrix.inverse(),
		.cameraPosition = view_transform.position,
	};

	buffer_helpers::cache_upload_buffer(rc, *view_buffer, vex::BufferDesc::CreateUniformBufferDesc("Scene View", byte_utils::size_of(_view)), byte_utils::as_bytes(_view));

	return _gfx.GetBindlessHandle(view_buffer.get_cbv());
}

vex::BindlessHandle VolcanoRenderer::_update_meshes(RenderContext& rc, const RenderScene& render_scene)
{
	for (const RenderScene::EntityRender& entity : render_scene.get_entities())
	{
		_register_mesh(rc, entity.triangle_mesh.get());
	}

	return _upload_dirty_list_content<RenderMesh>(rc, _meshes, mesh_buffer, "Mesh Buffer", [&](const RenderMesh& mesh) {
		return RenderMesh::GPU{
			.vertexBufferHandle = _gfx.GetBindlessHandle(mesh.vertex_buffer.get_srv()),
		};
	});
}

u32 VolcanoRenderer::_register_mesh(RenderContext& rc, MeshData* mesh_data)
{
	if (_registered_meshes.contains(mesh_data))
		return _registered_meshes[mesh_data];

	u32 mesh_id = _meshes.AllocateElement();
	RenderMesh& mesh = _meshes[mesh_id];

	const auto& vertices = mesh_data->get_vertices();
	buffer_helpers::cache_upload_buffer(rc, *mesh.vertex_buffer, vex::BufferDesc::CreateVertexBufferDesc("Mesh VB", byte_utils::size_of(vertices)), byte_utils::as_bytes(vertices));

	const auto& indices = mesh_data->get_indices();
	mesh.element_count = indices.size();
	buffer_helpers::cache_upload_buffer(rc, *mesh.index_buffer, vex::BufferDesc::CreateIndexBufferDesc("Mesh IB", byte_utils::size_of(indices)), byte_utils::as_bytes(indices));

	_registered_meshes[mesh_data] = mesh_id;
	return mesh_id;
}

vex::BindlessHandle VolcanoRenderer::_update_materials(RenderContext& rc, const RenderScene& render_scene)
{
	for (const RenderScene::EntityRender& entity : render_scene.get_entities())
	{
		_register_material(rc, entity.material.get());
	}

	return _upload_dirty_list_content<RenderMaterial>(rc, _materials, material_buffer, "Materials Buffer", [&](const RenderMaterial& material) {
		return RenderMaterial::GPU{
			.diffuse = material.diffuse,
			.emissive = material.emissive,
			.roughness = material.roughness,
			.metallic = material.metallic,
			.ARMTextureHandle = vex_helpers::get_bindless_handle_checked(rc, material.ARMTexture.get_srv_checked()),
			.diffuseTextureHandle = vex_helpers::get_bindless_handle_checked(rc, material.diffuseTexture.get_srv_checked()),
			.emissiveTextureHandle = vex_helpers::get_bindless_handle_checked(rc, material.emissiveTexture.get_srv_checked()),
			.normalsTextureHandle = vex_helpers::get_bindless_handle_checked(rc, material.normalsTexture.get_srv_checked()),
		};
	});
}

u32 VolcanoRenderer::_register_material(RenderContext& rc, const Material* material)
{
	if (!material)
		return _registered_materials[&default_material];

	if (_registered_materials.contains(material))
		return _registered_materials[material];

	fassert(material->is_of_type(PBRMaterial::get_class_static()));
	const PBRMaterial* pbr_material = object_cast<const PBRMaterial>(material);

	u32 material_id = _materials.AllocateElement();

	RenderMaterial& render_material = _materials[material_id];
    render_material.diffuse = pbr_material->get_diffuse_factor();
    render_material.metallic = pbr_material->get_metallic_factor();
    render_material.roughness = pbr_material->get_roughness_factor();
    render_material.emissive = pbr_material->get_emissive_factor();
    render_material.domain = pbr_material->get_domain();

    render_material.diffuseTexture = _register_texture(rc, pbr_material->get_diffuse_texture().get(), std::format("Material_{}_Diffuse", material_id), true);
    render_material.emissiveTexture = _register_texture(rc, pbr_material->get_emissive_texture().get(), std::format("Material_{}_Emissive", material_id), false);
    render_material.normalsTexture = _register_texture(rc, pbr_material->get_normal_texture().get(), std::format("Material_{}_Normals", material_id), false);

	render_material.ARMTexture = _register_texture(rc, pbr_material->get_metallic_roughness_texture().get(), std::format("Material_{}_ARM", material_id), false);

    // if (!material.ambientOcclusionTexture.empty() && material.ambientOcclusionTexture == material.roughnessTexture && material.roughnessTexture == material.metallicTexture)
    // {
    //     renderMaterial.ARMTexture = _register_texture(rc, pbr_material->get_metallic_roughness_texture().get(), std::format("Material_{}_ARM", material_id), false);
    // }
    // else if (!material.ambientOcclusionTexture.empty() || !material.roughnessTexture.empty() || !material.metallicTexture.empty())
    // {
    //     auto createChannelBinding = [&rc](const Texture* texture, std::string_view name, uint8_t channel, float defaultValue)
    //     {
    //         texture_helpers::TextureChannelBinding channelBinding;
    //         if (texture)
    //         {
    //             Texture tex = TextureImport::ImportTexture(texture);
    //             channelBinding.texture = texture_helpers::create_and_upload_texture(rc, std::string(name), tex, false);
    //         }
    //         channelBinding.channel = channel;
    //         channelBinding.defaultValue = defaultValue;
    //         return channelBinding;
    //     };
    //
    //     texture_helpers::TextureChannelBinding AOChannelBinding = createChannelBinding(material.ambientOcclusionTexture, std::format("Material_{}_AmbientOcclusion", material_id), 0, 1);
    //     texture_helpers::TextureChannelBinding roughnessChannelBinding = createChannelBinding(material.roughnessTexture, std::format("Material_{}_Roughness", material_id), 1, 1);
    //     texture_helpers::TextureChannelBinding metallicChannelBinding = createChannelBinding(material.metallicTexture, std::format("Material_{}_Metallic", material_id), 2, 0);
    //
    //     rc.gfx.DestroyTexture(renderMaterial.ARMTexture);
    //     renderMaterial.ARMTexture = texture_helpers::combine_texture_to_arm(rc, std::format("Material_{}_ARM", material_id), AOChannelBinding, roughnessChannelBinding, metallicChannelBinding, texture_helpers::TextureChannelBinding{});
    //
    //     defer_delete_resource({
    //     	AOChannelBinding.texture,
    //     	roughnessChannelBinding.texture,
    //     	metallicChannelBinding.texture
    //     });
    // }

	_registered_materials[material] = material_id;

	return material_id;
}

u32 VolcanoRenderer::_get_material_id(const Material* material)
{
	return _registered_materials.contains(material) ? _registered_materials[material] : _registered_materials[&default_material];
}

vex::BindlessHandle VolcanoRenderer::_update_entities(RenderContext& rc, const RenderScene& render_scene)
{
	const auto& scene_entities = render_scene.get_entities();

	std::vector<RenderEntity::GPU> entities;
	entities.resize(scene_entities.size());
	for (u32 object_id = 0; object_id < scene_entities.size(); ++object_id)
	{
		auto& scene_entity = scene_entities[object_id];
		auto& entity = entities[object_id];

		entity.model_matrix = scene_entity.transform.to_matrix_with_scale();
		entity.inv_model_matrix = entity.model_matrix.inverse();
	}

	buffer_helpers::cache_upload_buffer_grow_only(rc, *entities_buffer, vex::BufferDesc::CreateGenericBufferDesc("Scene Entities", byte_utils::size_of(entities)), byte_utils::as_bytes(entities));

	return _gfx.GetBindlessHandle(entities_buffer.get_srv());
}

vex::BindlessHandle VolcanoRenderer::_update_lights(RenderContext& rc, const RenderScene& render_scene)
{

	const CowVector<Light>& scene_lights = render_scene.get_lights();
	for (u32 light_id = 0; light_id < scene_lights.size(); ++light_id)
	{
		if (light_id >= _lights.Count())
			_lights.AllocateElement();

		const Light& scene_light = scene_lights[light_id];
		RenderLight& light = _lights[light_id];

		light.direction = -scene_light.direction.normalized();
		light.color_and_intensity = Color{ scene_light.color.r, scene_light.color.g, scene_light.color.b, scene_light.intensity };
		light.position = scene_light.position;
		light.angle = scene_light.spot_angle;
		light.range = scene_light.range;
		light.type = scene_light.type;

		_lights.DirtyElement(light_id);
	}

	std::vector<RenderLight*> shadow_lights;
	for (auto& light : _lights) {
		shadow_lights.push_back(&light);
	}
	_shadows.register_lights(rc, shadow_lights);

	return _upload_dirty_list_content<RenderLight>(rc, _lights, lights_buffer, "Scene Lights", [&](const RenderLight& light){
		return RenderLight::GPU{
			.color_and_intensity = light.color_and_intensity,
			.direction = light.direction,
			.type = static_cast<u32>(light.type),
			.position = light.position,
			.range = light.range,
			.angle = light.angle,
			.shadow_info_id = light.shadow_info_id,
		};
	});
}

void VolcanoRenderer::modify_shader_defines(std::vector<vex::ShaderDefine>& out_defines)
{
	out_defines.emplace_back("ENVIRONMENT_TYPE", std::to_string(std::to_underlying(_environment.get_type())));
	out_defines.emplace_back("HWRT_ENABLE", "0");
	out_defines.emplace_back("RAY_TRACED_SHADOWS", "1");
}

vex::Texture VolcanoRenderer::_register_texture(RenderContext& rc, const Texture* texture, std::string_view name, bool generate_mips)
{
	if (!texture)
		return _registered_textures[&default_texture];

	if (_registered_textures.contains(texture))
		return _registered_textures[texture];

	vex::Texture new_texture = texture_helpers::create_and_upload_texture(rc, name, *texture, generate_mips);
	_registered_textures[texture] = new_texture;
	return new_texture;
}

vex::Texture VolcanoRenderer::_get_texture(const Texture* texture)
{
	if (_registered_textures.contains(texture))
		return _registered_textures[texture];

	return _registered_textures[&default_texture];
}

void VolcanoRenderer::defer_delete_resource(std::vector<std::variant<vex::Buffer, vex::Texture>> deletions)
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
		const vex::ShaderKey key {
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
