module;

#include <raw_resources/shaders/depth_prepass.slang.gen.h>
#include <raw_resources/shaders/pbr_forward.slang.gen.h>
#include <raw_resources/shaders/shadow_depth.slang.gen.h>

#include <ShaderCompiler/ShaderCompilerSettings.h>
#include <VexMacros.h>
#include <rendering/render_data_macros.h>

#if defined(__linux__)
#include <X11/Xlib.h>
#include <wayland-client.h>
#endif

#if defined(_WIN32)
#include <Windows.h>
#endif

module feather.vex_renderer;

import std.compat;
import feather.rendering;
import Vex;

namespace feather {

DEFINE_RENDER_DATA_TYPES(vex::BindlessHandle);

using namespace vex;

vex::PlatformWindowHandle VexRenderer::_create_vex_window(const NativeWindowHandle& native) {
#if defined(__linux__)
	if (const auto* x11 = std::get_if<X11WindowHandle>(&native)) {
		return { PlatformWindowHandle::X11Handle { .window = static_cast<::Window>(x11->window),
												   .display = static_cast<Display*>(x11->display) } };
	}
	if (const auto* wayland = std::get_if<WaylandWindowHandle>(&native)) {
		return { PlatformWindowHandle::WaylandHandle { .window = static_cast<::wl_surface*>(wayland->surface),
													   .display = static_cast<::wl_display*>(wayland->display) } };
	}
#elif defined(_WIN32)
	if (const auto* win32 = std::get_if<Win32WindowHandle>(&native)) {
		return { PlatformWindowHandle::WindowsHandle { .window = static_cast<HWND>(win32->hwnd) } };
	}
#endif
	// macOS is not implemented yet.
	fassert(false, "VexRenderer : No supported video driver found");
	return {};
}

static Path _engine_shader_path() {
	return FileSystem::get()->to_disk_path("engine://shaders");
}

VexRenderer::VexRenderer()
		: graphics(
				  vex::GraphicsCreateDesc {
						  .platformWindow = { .windowHandle = _create_vex_window(
													  DisplayServer::get()->get_main_window().get_native_handle()
											  ),
											  .width = static_cast<uint32_t>(
													  DisplayServer::get()->get_main_window().get_size().width
											  ),
											  .height = static_cast<uint32_t>(
													  DisplayServer::get()->get_main_window().get_size().height
											  ) },
						  .enableGPUDebugLayer = !VEX_SHIPPING,
						  .enableGPUBasedValidation = !VEX_SHIPPING,
				  }
		  )
		, _use_reverse_z { true } {
	// Setup samplers
	std::array<vex::StaticTextureSampler, 3> samplers {
		vex::StaticTextureSampler::CreateSampler(vex::FilterMode::Linear, vex::AddressMode::Clamp),
		vex::StaticTextureSampler::CreateSampler(vex::FilterMode::Point, vex::AddressMode::Clamp),
		[&] {
			vex::StaticTextureSampler s;
			s.minFilter = FilterMode::Linear;
			s.magFilter = FilterMode::Linear;
			s.addressU = vex::AddressMode::Clamp;
			s.addressV = vex::AddressMode::Clamp;
			s.compareOp = _use_reverse_z ? vex::CompareOp::GreaterEqual : vex::CompareOp::Less;
			return s;
		}(),
	};

	graphics.SetStaticSamplers(samplers);

	vex::CommandContext ctx = graphics.CreateCommandContext(vex::QueueType::Graphics);

	// Create GPU buffers
	// GPU memory, so each view's upload is ordered with the draws; a CPU-written buffer would keep the last one.
	_camera_uniform_buffer = graphics.CreateBuffer(
			{
					.name = "Camera Uniforms",
					.byteSize = sizeof(CameraBufferData),
					.usage = vex::BufferUsage::ShaderReadUniform,
					.memoryLocality = vex::ResourceMemoryLocality::GPUOnly,
			}
	);
	_lights_structured_buffer =
			graphics.CreateBuffer(vex::BufferDesc::CreateGenericBufferDesc("Lights Buffer", sizeof(LightBufferData)));

	_per_entity_uniform_buffer = graphics.CreateBuffer(
			{
					.name = "Per-Entity Uniform",
					.byteSize = sizeof(InstanceBufferData),
					.usage = vex::BufferUsage::ShaderReadUniform,
					.memoryLocality = vex::ResourceMemoryLocality::GPUOnly,
			}
	);

	_material_buffer = graphics.CreateBuffer(
			{
					.name = "Material Buffer",
					.byteSize = sizeof(PbrMaterialBufferData),
					.usage = vex::BufferUsage::ShaderReadUniform,
					.memoryLocality = vex::ResourceMemoryLocality::GPUOnly,
			}
	);

	// Create default textures
	// White 1x1 texture
	{
		std::array<uint8_t, 4> whitePixel = { 255, 255, 255, 255 };
		_default_white_texture = graphics.CreateTexture(
				{ .name = "Default White",
				  .type = vex::TextureType::Texture2D,
				  .format = vex::TextureFormat::RGBA8_UNORM,
				  .width = 1,
				  .height = 1,
				  .usage = vex::TextureUsage::ShaderRead }
		);
		std::span bytes = to_bytes(whitePixel);
		ctx.EnqueueDataUpload(_default_white_texture, bytes, vex::TextureRegion::SingleMip(0));
		ctx.Barrier(_default_white_texture, RHIBarrierAccess::ShaderRead);
		_default_white_handle = graphics.GetBindlessHandle(
				vex::TextureBinding { .texture = _default_white_texture, .usage = vex::TextureBindingUsage::ShaderRead }
		);
	}

	// Default normal map (0.5, 0.5, 1.0, 1.0)
	{
		std::array<uint8_t, 4> normalPixel = { 128, 128, 255, 255 };
		_default_normal_texture = graphics.CreateTexture(
				{ .name = "Default Normal",
				  .type = vex::TextureType::Texture2D,
				  .format = vex::TextureFormat::RGBA8_UNORM,
				  .width = 1,
				  .height = 1,
				  .usage = vex::TextureUsage::ShaderRead }
		);
		ctx.EnqueueDataUpload(_default_normal_texture, to_bytes(normalPixel), vex::TextureRegion::SingleMip(0));
		ctx.Barrier(_default_normal_texture, RHIBarrierAccess::ShaderRead);
		_default_normal_handle = graphics.GetBindlessHandle(
				vex::TextureBinding { .texture = _default_normal_texture,
									  .usage = vex::TextureBindingUsage::ShaderRead }
		);
	}

	// Default metallic/roughness (0, 1, 0, 0) - non-metallic, rough
	{
		std::array<uint8_t, 4> mrPixel = { 0, 255, 0, 0 };
		_default_metallic_roughness_texture = graphics.CreateTexture(
				{ .name = "Default Metallic/Roughness",
				  .type = vex::TextureType::Texture2D,
				  .format = vex::TextureFormat::RGBA8_UNORM,
				  .width = 1,
				  .height = 1,
				  .usage = vex::TextureUsage::ShaderRead }
		);
		ctx.EnqueueDataUpload(_default_metallic_roughness_texture, to_bytes(mrPixel), vex::TextureRegion::SingleMip(0));
		ctx.Barrier(_default_metallic_roughness_texture, RHIBarrierAccess::ShaderRead);
		_default_mr_handle = graphics.GetBindlessHandle(
				vex::TextureBinding { .texture = _default_metallic_roughness_texture,
									  .usage = vex::TextureBindingUsage::ShaderRead }
		);
	}

	// Initialize shader compiler with the shader directory on the include path
	// (needed for Slang import resolution even when compiling from embedded source)
	_shader_compiler = vex::ShaderCompiler(
			vex::sc::ShaderCompilerSettings {
					.shaderIncludeDirectories = { _engine_shader_path() },
			}
	);
	_compile_engine_shaders();
	_build_draw_descs();

	graphics.Submit(ctx);
}

vex::Texture VexRenderer::_create_depth_texture(uint32_t width, uint32_t height) {
	return graphics.CreateTexture(
			{
					.name = "Depth Texture",
					.type = vex::TextureType::Texture2D,
					.format = vex::TextureFormat::D32_FLOAT,
					.width = width,
					.height = height,
					.usage = vex::TextureUsage::DepthStencil | TextureUsage::ShaderRead,
					.clearValue =
							vex::TextureClearValue {
									.depth = _use_reverse_z ? 0.0f : 1.0f,
							},
			}
	);
}

vex::Texture VexRenderer::_create_color_texture(RenderTargetFormat format, uint32_t width, uint32_t height) {
	vex::TextureFormat vex_format = vex::TextureFormat::RGBA8_UNORM;
	switch (format) {
	case RenderTargetFormat::DEFAULT:
		vex_format = graphics.GetCurrentPresentTexture().desc.format;
		break;
	case RenderTargetFormat::RGBA8_UNORM:
		break;
	case RenderTargetFormat::RGBA16_FLOAT:
		vex_format = vex::TextureFormat::RGBA16_FLOAT;
		break;
	}

	return graphics.CreateTexture(
			{
					.name = "Target Color",
					.type = vex::TextureType::Texture2D,
					.format = vex_format,
					.width = width,
					.height = height,
					.usage = vex::TextureUsage::RenderTarget | TextureUsage::ShaderRead,
			}
	);
}

vex::Texture VexRenderer::_get_color_texture(const TargetData& target) {
	return target.desc.kind == RenderTargetKind::WINDOW ? graphics.GetCurrentPresentTexture() : target.color;
}

void VexRenderer::_destroy_textures(const TargetData& target) {
	graphics.FlushGPU();
	graphics.DestroyTexture(target.depth);
	if (target.desc.kind == RenderTargetKind::TEXTURE)
		graphics.DestroyTexture(target.color);
}

void VexRenderer::_create_target(RID target, const RenderTargetDesc& desc) {
	fassert(desc.depth, "VexRenderer: targets without depth are not supported");
	// Graphics owns a single swapchain, so a second window target has nothing to present through.
	fassert(desc.kind != RenderTargetKind::WINDOW ||
					std::ranges::none_of(
							_targets,
							[](const auto& entry) { return entry.second.desc.kind == RenderTargetKind::WINDOW; }
					),
			"VexRenderer: only one window target is supported");

	TargetData data { .desc = desc };
	if (desc.kind == RenderTargetKind::TEXTURE)
		data.color = _create_color_texture(desc.color_format, desc.width, desc.height);
	data.depth = _create_depth_texture(desc.width, desc.height);
	_targets[target] = data;
}

void VexRenderer::_resize_target(RID target, uint32_t width, uint32_t height) {
	const auto it = _targets.find(target);
	fassert(it != _targets.end(), "VexRenderer: resize of an unknown render target");

	TargetData& data = it->second;
	_destroy_textures(data);
	data.desc.width = width;
	data.desc.height = height;
	if (data.desc.kind == RenderTargetKind::TEXTURE)
		data.color = _create_color_texture(data.desc.color_format, width, height);
	data.depth = _create_depth_texture(width, height);

	if (data.desc.kind == RenderTargetKind::WINDOW)
		graphics.OnWindowResized(width, height);
}

void VexRenderer::_destroy_target(RID target) {
	const auto it = _targets.find(target);
	if (it == _targets.end())
		return;

	_destroy_textures(it->second);
	_targets.erase(it);
}

void VexRenderer::_read_back(RID target, const ReadbackRequest& request) {
	const auto it = _targets.find(target);
	if (it == _targets.end() || it->second.desc.kind != RenderTargetKind::TEXTURE) {
		request.complete({});
		return;
	}

	auto ctx = graphics.CreateCommandContext(vex::QueueType::Graphics);
	const auto readback = ctx.EnqueueDataReadback(it->second.color, vex::TextureRegion::SingleMip(0));
	graphics.WaitForTokenOnCPU(graphics.Submit(ctx));

	ReadbackResult result {
		.width = it->second.desc.width,
		.height = it->second.desc.height,
	};
	result.data.resize(readback.GetDataByteSize());
	readback.ReadData(std::span<std::byte>(result.data));

	const uint32_t pixel_size = it->second.color.desc.format == vex::TextureFormat::RGBA16_FLOAT ? 8 : 4;
	// ReadData strips the GPU row alignment, so rows are tightly packed.
	result.row_pitch = result.width * pixel_size;
	request.complete(std::move(result));
}

void VexRenderer::_reload_shaders() {
	_shader_compiler.RecompileChangedShaders();
	_shader_draw_desc_cache.clear();
	_build_draw_descs();
}

void VexRenderer::_render_scene(const RenderScene capture) {
	auto ctx = graphics.CreateCommandContext(vex::QueueType::Graphics);

	// Check if there are any shadow-casting lights
	bool hasShadows = false;
	for (const auto& light : capture.get_lights()) {
		if (light.cast_shadows) {
			hasShadows = true;
			break;
		}
	}

	// Shadow maps and the light buffer don't depend on the camera, so every view shares them.
	if (hasShadows) {
		VEX_GPU_SCOPED_EVENT(ctx, "Shadow Pass");
		_render_shadow_pass(capture, ctx);
	}
	_upload_lights_buffer(capture, ctx);

	// Texture targets are drawn first so window views and blits can consume them. A view whose target
	// was destroyed after its frame was committed is dropped.
	std::vector<const RenderView*> views;
	for (const RenderView& view : capture.get_views()) {
		if (_targets.contains(view.target))
			views.push_back(&view);
	}
	std::ranges::stable_sort(views, {}, [this](const RenderView* view) {
		return _targets.at(view->target).desc.kind != RenderTargetKind::TEXTURE;
	});

	// A target's color and depth are cleared by the first view that draws into it.
	std::unordered_set<RID> cleared;
	bool presents = false;
	for (const RenderView* view_ptr : views) {
		const RenderView& view = *view_ptr;
		const TargetData& target = _targets.at(view.target);
		const bool clear = cleared.insert(view.target).second;

		_upload_camera_uniforms(view, ctx);

		{
			VEX_GPU_SCOPED_EVENT(ctx, "Depth Pre-Pass");
			_render_depth_pre_pass(capture, target, view, ctx, clear);
		}
		{
			VEX_GPU_SCOPED_EVENT(ctx, "Forward Pass");
			_render_forward_pass(capture, target, view, ctx, clear);
		}

		presents |= target.desc.kind == RenderTargetKind::WINDOW;
	}

	for (const RenderBlit& blit : capture.get_blits()) {
		const auto source = _targets.find(blit.source);
		const auto destination = _targets.find(blit.destination);
		if (source == _targets.end() || destination == _targets.end())
			continue;
		fassert(source->second.desc.kind == RenderTargetKind::TEXTURE, "VexRenderer: only textures can be blitted");

		const RenderTargetDesc& from = source->second.desc;
		const RenderTargetDesc& to = destination->second.desc;
		// A window shrunk below the blit leaves nowhere to copy to.
		if (blit.x + from.width > to.width || blit.y + from.height > to.height)
			continue;

		vex::TextureRegion source_region = vex::TextureRegion::SingleMip(0);
		source_region.extent = { from.width, from.height, 1 };
		vex::TextureRegion destination_region = source_region;
		destination_region.offset = { blit.x, blit.y, 0 };

		ctx.Copy(
				source->second.color,
				_get_color_texture(destination->second),
				{ .srcRegion = source_region, .dstRegion = destination_region }
		);
	}

	graphics.Submit(ctx);
	if (presents)
		graphics.Present();
}

void VexRenderer::_compile_engine_shaders() {
	// For each engine shader file, prefer the real file on disk (enables hot-reload and
	// developer override), falling back to the embedded source when no file exists.
	const Path shader_path = _engine_shader_path();
	auto get_filepath = [&](const char* filename) -> std::string {
		auto real_path = shader_path / filename;
		if (FileSystem::get()->exists(real_path)) {
			return real_path.string();
		}
		return std::string("engine://shaders/") + filename;
	};

	auto compile = [&](const std::string& filepath,
					   std::string_view entry_point,
					   vex::ShaderType type,
					   const std::span<const uint8_t> embedded_src) {
		fassert(embedded_src.size() > 1, std::format("Embedded shader source is empty for {}", filepath));
		vex::ShaderKey key {
			.filepath = filepath,
			.entryPoint = std::string(entry_point),
			.type = type,
			.compiler = vex::ShaderCompilerBackend::Slang,
		};
		if (filepath.starts_with("engine://")) {
			std::string_view content(reinterpret_cast<const char*>(embedded_src.data()));
			_shader_compiler.CompileShaderFromSourceCode(key, content);
		}
		else {
			_shader_compiler.CompileShaderFromFilepath(key);
		}
	};

	_depth_prepass_path = get_filepath("depth_prepass.slang");
	compile(_depth_prepass_path, "Vertex", vex::ShaderType::VertexShader, shaders_depth_prepass_slang);
	compile(_depth_prepass_path, "Pixel", vex::ShaderType::PixelShader, shaders_depth_prepass_slang);

	_pbr_forward_path = get_filepath("pbr_forward.slang");
	compile(_pbr_forward_path, "VSMain", vex::ShaderType::VertexShader, shaders_pbr_forward_slang);
	compile(_pbr_forward_path, "PSMain", vex::ShaderType::PixelShader, shaders_pbr_forward_slang);

	_shadow_depth_path = get_filepath("shadow_depth.slang");
	compile(_shadow_depth_path, "VSMain", vex::ShaderType::VertexShader, shaders_shadow_depth_slang);
	compile(_shadow_depth_path, "PSMain", vex::ShaderType::PixelShader, shaders_shadow_depth_slang);
}

void VexRenderer::_build_draw_descs() {
	vex::DepthStencilState depthStencilState {
		.depthTestEnabled = true,
		.depthWriteEnabled = true,
		.depthCompareOp = _use_reverse_z ? vex::CompareOp::GreaterEqual : vex::CompareOp::Less,
	};

	auto get_view = [&](const std::string& filepath, std::string_view entry_point, vex::ShaderType type) {
		return _shader_compiler.GetShaderView(
				{
						.filepath = filepath,
						.entryPoint = std::string(entry_point),
						.type = type,
						.compiler = vex::ShaderCompilerBackend::Slang,
				}
		);
	};

	_depth_pre_pass_desc = vex::DrawDesc {
		.vertexShader = get_view(_depth_prepass_path, "Vertex", vex::ShaderType::VertexShader),
		.pixelShader = get_view(_depth_prepass_path, "Pixel", vex::ShaderType::PixelShader),
		.rasterizerState = {},
		.depthStencilState = depthStencilState,
	};

	_pbr_draw_desc = vex::DrawDesc {
		.vertexShader = get_view(_pbr_forward_path, "VSMain", vex::ShaderType::VertexShader),
		.pixelShader  = get_view(_pbr_forward_path, "PSMain", vex::ShaderType::PixelShader),
		.rasterizerState = {
			.cullMode = vex::CullMode::Back,
			.depthBiasEnabled = true,
			.depthBiasConstantFactor = -0.9f,
			.depthBiasClamp = -1.0f,
		},
		.depthStencilState = depthStencilState,
	};

	_shadow_draw_desc = vex::DrawDesc {
		.vertexShader = get_view(_shadow_depth_path, "VSMain", vex::ShaderType::VertexShader),
		.pixelShader = get_view(_shadow_depth_path, "PSMain", vex::ShaderType::PixelShader),
		.depthStencilState = depthStencilState,
	};
}

std::string VexRenderer::_get_shader_virtual_path(const Shader& shader) const {
	if (shader.is_path_based())
		return std::string(shader.get_source());
	auto resource_path = shader.get_path();
	return resource_path.empty() ? std::string("user://shaders/") + std::to_string(reinterpret_cast<uintptr_t>(&shader))
								 : std::string("user://shaders/") + resource_path.string();
}

void VexRenderer::_compile_shader(Shader& shader) {
	if (!shader.is_valid())
		return;

	std::string filepath = _get_shader_virtual_path(shader);
	auto compile = [&](std::string_view entry, ShaderType type) {
		ShaderKey key {
			.filepath = filepath,
			.entryPoint = std::string(entry),
			.type = type,
			.compiler = ShaderCompilerBackend::Slang,
		};
		if (shader.is_source_based())
			_shader_compiler.CompileShaderFromSourceCode(key, shader.get_source());
		else
			_shader_compiler.CompileShaderFromFilepath(key);
	};

	compile(shader.get_vertex_entry(), ShaderType::VertexShader);
	compile(shader.get_pixel_entry(), ShaderType::PixelShader);
}

// TODO: ShaderMaterial shaders still assume input-assembler vertex attributes (POSITION/NORMAL/TEXCOORD).
// Vex no longer binds vertex buffers, so they must fetch MeshVertex via SV_VertexID from the bindless
// vertex buffer handle (first push constant, see pbr_forward.slang) before they work again.
vex::DrawDesc& VexRenderer::_get_or_build_shader_draw_desc(Shader& shader) {
	auto it = _shader_draw_desc_cache.find(&shader);
	if (it != _shader_draw_desc_cache.end())
		return it->second;

	_compile_shader(shader);

	std::string filepath = _get_shader_virtual_path(shader);
	auto get_view = [&](std::string_view entry, ShaderType type) {
		ShaderKey key { .filepath = filepath,
						.entryPoint = std::string(entry),
						.type = type,
						.compiler = ShaderCompilerBackend::Slang };
		return _shader_compiler.GetShaderView(key);
	};

	vex::DrawDesc desc = _pbr_draw_desc;
	desc.vertexShader = get_view(shader.get_vertex_entry(), ShaderType::VertexShader);
	desc.pixelShader = get_view(shader.get_pixel_entry(), ShaderType::PixelShader);

	return _shader_draw_desc_cache.emplace(&shader, std::move(desc)).first->second;
}

void VexRenderer::_render_depth_pre_pass(
		const RenderScene& capture,
		const TargetData& target,
		const RenderView& view,
		vex::CommandContext& ctx,
		bool clear
) {
	if (clear)
		ctx.ClearTexture(target.depth);
	_set_view_rect(target, view, ctx);

	const DepthStencilBinding depthStencilBinding { .texture = target.depth };

	const auto& entities = capture.get_entities();
	for (const auto& entity : entities) {
		auto& meshBuffers = _get_or_create_mesh_buffers(entity.triangle_mesh, ctx);

		std::array<ResourceBinding, 2> bindings {
			_vertex_buffer_binding(meshBuffers),
			BufferBinding { .buffer = _camera_uniform_buffer, .usage = BufferBindingUsage::UniformBuffer },
		};

		std::array<BindlessHandle, 2> handles;
		graphics.GetBindlessHandles(bindings, handles);
		ConstantBinding constant_bindings { std::span(handles) };

		vex::IndexBufferBinding indexBufferBinding {
			.buffer = meshBuffers.index_buffer,
			.format = vex::IndexFormat::U32,
		};

		ctx.DrawIndexed(
				_depth_pre_pass_desc,
				{
						.depthStencil = &depthStencilBinding,
						.indexBuffer = indexBufferBinding,
				},
				constant_bindings,
				bindings,
				meshBuffers.index_count
		);
	}
}

// Shadow pass implementation
void VexRenderer::_render_shadow_pass(const RenderScene& capture, vex::CommandContext& ctx) {
	const auto& lights = capture.get_lights();
	_light_to_shadow_map_index.clear();
	_light_view_proj_cache.clear();

	size_t shadow_map_index = 0;
	for (size_t i = 0; i < lights.size(); ++i) {
		const auto& light = lights[i];
		if (!light.cast_shadows)
			continue;

		static constexpr size_t w = 1024 * 2;
		static constexpr size_t h = 1024 * 2;
		// Ensure we have a shadow map
		if (i >= _shadow_maps.size()) {
			_shadow_maps.push_back(graphics.CreateTexture(
					{
							.name = "Shadow Map",
							.type = vex::TextureType::Texture2D,
							.format = vex::TextureFormat::D32_FLOAT,
							.width = w,
							.height = h,
							.usage = vex::TextureUsage::DepthStencil | vex::TextureUsage::ShaderRead,
							.clearValue =
									vex::TextureClearValue {
											.depth = _use_reverse_z ? 0.0f : 1.0f,
									},
					}
			));
		}

		vex::Texture& shadow_map = _shadow_maps[i];
		auto shadow_map_binding = vex::TextureBinding(shadow_map, TextureBindingUsage::ShaderRead);

		_light_to_shadow_map_index[static_cast<uint32_t>(i)] = graphics.GetBindlessHandle(shadow_map_binding);

		// Compute light view-projection matrix and cache it for _upload_lights_buffer
		const Matrix lightVP = _compute_light_view_proj(light, capture);
		_light_view_proj_cache[static_cast<uint32_t>(i)] = lightVP;

		// Set render target (depth-only)
		ctx.ClearTexture(shadow_map);
		const DepthStencilBinding shadowDepthBinding { .texture = shadow_map };
		ctx.SetViewport(0, 0, w, h);
		ctx.SetScissor(0, 0, w, h);

		// Render entities
		const auto& entities = capture.get_entities();
		for (const auto& entity : entities) {
			if (!entity.cast_shadows)
				continue;

			// Get mesh buffers
			auto& meshBuffers = _get_or_create_mesh_buffers(entity.triangle_mesh, ctx);

			// Upload uniforms (MVP matrix from light's perspective)
			Matrix model = entity.transform.to_matrix_with_scale();
			Matrix mvp = model * lightVP;

			// Draw
			vex::IndexBufferBinding indexBufferBinding {
				.buffer = meshBuffers.index_buffer,
				.format = vex::IndexFormat::U32,
			};

			struct ShadowUniforms {
				Matrix4x4f mvp;
				vex::BindlessHandle vertex_buffer_handle;
			};
			const vex::BufferBinding vertex_binding = _vertex_buffer_binding(meshBuffers);
			std::array<ResourceBinding, 1> bindings { vertex_binding };
			ShadowUniforms shadow_uniforms {
				.mvp = mvp,
				.vertex_buffer_handle = graphics.GetBindlessHandle(vertex_binding),
			};

			ctx.DrawIndexed(
					_shadow_draw_desc,
					{
							.depthStencil = &shadowDepthBinding,
							.indexBuffer = indexBufferBinding,
					},
					vex::ConstantBinding(shadow_uniforms),
					bindings,
					meshBuffers.index_count
			);
		}
	}
}

void VexRenderer::_render_forward_pass(
		const RenderScene& capture,
		const TargetData& target,
		const RenderView& view,
		vex::CommandContext& ctx,
		bool clear
) {
	auto backBuffer = _get_color_texture(target);
	if (clear)
		ctx.ClearTexture(backBuffer);

	_set_view_rect(target, view, ctx);

	// Render entities
	const auto& entities = capture.get_entities();
	for (const auto& entity : entities) {
		auto& meshBuffers = _get_or_create_mesh_buffers(entity.triangle_mesh, ctx);

		vex::DrawDesc* draw_desc = &_pbr_draw_desc;
		if (const auto* shaderMat = object_cast<const ShaderMaterial>(entity.material.get())) {
			if (auto shader = shaderMat->get_shader(); shader && shader->is_valid())
				draw_desc = &_get_or_build_shader_draw_desc(*shader);
		}

		const PBRMaterial* pbrMat = object_cast<const PBRMaterial>(entity.material.get());
		if (!pbrMat) {
			static PBRMaterial defaultMat;
			pbrMat = &defaultMat;
		}

		// Get texture handles
		vex::BindlessHandle baseColorHandle =
				_get_texture_handle(pbrMat->get_base_color_texture().get(), ctx, _default_white_handle);
		vex::BindlessHandle metallicRoughnessHandle =
				_get_texture_handle(pbrMat->get_metallic_roughness_texture().get(), ctx, _default_mr_handle);
		vex::BindlessHandle normalHandle =
				_get_texture_handle(pbrMat->get_normal_texture().get(), ctx, _default_normal_handle);
		vex::BindlessHandle emissiveHandle = _get_texture_handle(pbrMat->get_emissive_texture().get(), ctx, { 0 });

		// Build per-entity uniforms
		InstanceBufferData entity_uniforms;

		entity_uniforms.model = entity.transform.to_matrix_with_scale();
		entity_uniforms.normalMatrix = _compute_normal_matrix(entity_uniforms.model);

		PbrMaterialBufferData materialData;

		materialData.baseColorFactor = pbrMat->get_base_color_factor();
		materialData.metallicFactor = pbrMat->get_metallic_factor();
		materialData.roughnessFactor = pbrMat->get_roughness_factor();
		materialData.emissiveFactor = pbrMat->get_emissive_factor();
		materialData.baseColorHandle = baseColorHandle;
		materialData.metallicRoughnessHandle = metallicRoughnessHandle;
		materialData.normalHandle = normalHandle;
		materialData.emissiveHandle = emissiveHandle;

		ctx.EnqueueDataUpload(_material_buffer, to_bytes(materialData));

		std::vector<ResourceBinding> tracked_bindings;
		for (auto& shadowMap : _shadow_maps) {
			tracked_bindings.push_back(
					TextureBinding { .texture = shadowMap, .usage = TextureBindingUsage::ShaderRead }
			);
		}

		// Draw
		vex::IndexBufferBinding indexBufferBinding {
			.buffer = meshBuffers.index_buffer,
			.format = vex::IndexFormat::U32,
		};

		std::array renderTargets = { vex::RenderTargetBinding { .texture = backBuffer } };
		const DepthStencilBinding depthStencilBinding { .texture = target.depth };

		ctx.EnqueueDataUpload(_per_entity_uniform_buffer, to_bytes(entity_uniforms));

		std::array<ResourceBinding, 5> bindings {
			_vertex_buffer_binding(meshBuffers),
			BufferBinding::CreateUniform(_camera_uniform_buffer),
			BufferBinding::CreateUniform(_per_entity_uniform_buffer),
			BufferBinding::CreateUniform(_material_buffer),
			BufferBinding::CreateStructured<LightBufferData>(_lights_structured_buffer, 0, capture.get_light_count())
		};

		std::array<BindlessHandle, 5> handles;
		graphics.GetBindlessHandles(bindings, handles);
		tracked_bindings.append_range(bindings);
		std::vector<uint32_t> push_data(handles.size());
		std::copy_n(reinterpret_cast<uint32_t*>(handles.data()), handles.size(), push_data.begin());
		push_data.push_back(capture.get_light_count());

		ConstantBinding constant_bindings { std::span(push_data) };
		ctx.DrawIndexed(
				*draw_desc,
				{
						.renderTargets = renderTargets,
						.depthStencil = &depthStencilBinding,
						.indexBuffer = indexBufferBinding,
				},
				constant_bindings,
				tracked_bindings,
				meshBuffers.index_count
		);
	}
}

void VexRenderer::_set_view_rect(const TargetData& target, const RenderView& view, vex::CommandContext& ctx) const {
	const Rect2i rect = view.rect.is_full()
			? Rect2i { 0, 0, static_cast<int32_t>(target.desc.width), static_cast<int32_t>(target.desc.height) }
			: view.rect;
	ctx.SetViewport(rect.x, rect.y, rect.width, rect.height);
	ctx.SetScissor(rect.x, rect.y, rect.width, rect.height);
}

void VexRenderer::_upload_camera_uniforms(const RenderView& view, vex::CommandContext& ctx) const {
	const auto& transform = view.camera_transform;
	const auto& projection = _use_reverse_z ? view.projection.create_reverse_z() : view.projection;

	Matrix world_to_camera = transform.to_matrix_no_scale().inverse();
	Matrix proj = projection.get_matrix();
	Matrix viewProj = world_to_camera * proj;

	CameraBufferData uniforms;

	uniforms.viewProj = viewProj;
	uniforms.cameraPos = transform.position;

	std::span<const std::byte> bytes = to_bytes(uniforms);
	ctx.EnqueueDataUpload(_camera_uniform_buffer, bytes);
}

void VexRenderer::_upload_lights_buffer(const RenderScene& capture, vex::CommandContext& ctx) {
	const auto& lights = capture.get_lights();

	std::vector<LightBufferData> gpuLights;
	for (size_t i = 0; i < lights.size(); ++i) {
		const auto& light = lights[i];
		LightBufferData gpuLight {};
		gpuLight.type = static_cast<uint32_t>(light.type);
		gpuLight.position = light.position;
		gpuLight.direction = light.direction;
		gpuLight.color = Color(light.color.r, light.color.g, light.color.b, light.intensity);
		gpuLight.range = light.range;
		gpuLight.spotAngleCos = std::cos(deg_to_rad(light.spot_angle));
		auto vp_it = _light_view_proj_cache.find(static_cast<uint32_t>(i));
		gpuLight.viewProj =
				(vp_it != _light_view_proj_cache.end()) ? vp_it->second : _compute_light_view_proj(light, capture);

		// Shadow map index
		auto it = _light_to_shadow_map_index.find(static_cast<uint32_t>(i));
		gpuLight.shadowMapHandle = (it != _light_to_shadow_map_index.end()) ? it->second : vex::GInvalidBindlessHandle;
		gpuLight.shadowBias = 0.0001f;

		gpuLights.push_back(gpuLight);
	}

	if (!gpuLights.empty()) {
		auto bytes = std::as_bytes(std::span(gpuLights));

		if (_lights_structured_buffer.desc.byteSize != bytes.size()) {
			auto old_buffer = _lights_structured_buffer;
			_lights_structured_buffer =
					graphics.CreateBuffer(vex::BufferDesc::CreateGenericBufferDesc("Lights Buffer", bytes.size()));

			graphics.DestroyBuffer(old_buffer);
		}

		ctx.EnqueueDataUpload(_lights_structured_buffer, bytes);
	}
}

vex::BufferBinding VexRenderer::_vertex_buffer_binding(const MeshBuffers& mesh) {
	return vex::BufferBinding { .buffer = mesh.vertex_buffer,
								.usage = vex::BufferBindingUsage::StructuredBuffer,
								.strideByteSize = static_cast<uint32_t>(sizeof(Vertex)) };
}

VexRenderer::MeshBuffers&
VexRenderer::_get_or_create_mesh_buffers(const std::shared_ptr<MeshData>& mesh, vex::CommandContext& ctx) {
	auto it = _mesh_cache.find(mesh);
	if (it != _mesh_cache.end()) {
		return it->second;
	}

	// Create vertex buffer
	const auto& vertices = mesh->get_vertices();
	vex::Buffer vb =
			graphics.CreateBuffer(vex::BufferDesc::CreateVertexBufferDesc("Mesh VB", sizeof(Vertex) * vertices.size()));
	ctx.EnqueueDataUpload(vb, std::as_bytes(std::span<const Vertex>(vertices)));

	// Create index buffer
	const auto& indices = mesh->get_indices();
	vex::Buffer ib =
			graphics.CreateBuffer(vex::BufferDesc::CreateIndexBufferDesc("Mesh IB", sizeof(uint32_t) * indices.size()));
	ctx.EnqueueDataUpload(ib, std::as_bytes(std::span<const Index>(indices)));

	ctx.Barrier(vb, RHIBarrierAccess::MemoryRead);
	ctx.Barrier(ib, RHIBarrierAccess::MemoryRead);

	MeshBuffers buffers { vb, ib, static_cast<uint32_t>(indices.size()) };
	_mesh_cache[mesh] = buffers;
	return _mesh_cache[mesh];
}

VexRenderer::TextureGPUData& VexRenderer::_get_or_create_texture(const Texture* texture, vex::CommandContext& ctx) {
	auto it = _texture_cache.find(texture);
	if (it != _texture_cache.end()) {
		return it->second;
	}

	// TODO: Implement actual texture loading from Texture resource
	// For now, return default white texture data
	TextureGPUData gpuData { _default_white_texture, _default_white_handle };
	_texture_cache[texture] = gpuData;
	return _texture_cache[texture];
}

vex::BindlessHandle
VexRenderer::_get_texture_handle(const Texture* texture, vex::CommandContext& ctx, vex::BindlessHandle default_handle) {
	if (!texture) {
		return default_handle;
	}

	auto& gpuData = _get_or_create_texture(texture, ctx);
	return gpuData.bindless_handle;
}

Matrix VexRenderer::_compute_light_view_proj(const Light& light, const RenderScene& capture) const {
	if (light.type == LightType::Directional) {
		Vector3 sceneCenter = _compute_scene_center(capture);
		float sceneRadius = _compute_scene_radius(capture, sceneCenter);

		Vector3 lightPos = sceneCenter - light.direction; // * (sceneRadius * 2.0f);
		Matrix view = Matrix::look_at(lightPos, sceneCenter, Vector3(0, 1, 0));
		auto nearFar = std::make_pair(-sceneRadius * 4.0f, sceneRadius * 4.0f);
		if (_use_reverse_z) {
			std::swap(nearFar.first, nearFar.second);
		}
		Matrix proj = Matrix::orthographic(sceneRadius * 2.0f, sceneRadius * 2.0f, nearFar.first, nearFar.second);
		return view * proj;
	}

	if (light.type == LightType::Spot) {
		Matrix view = Matrix::look_at(light.position, light.position + light.direction, Vector3(0, 1, 0));
		float fov = light.spot_angle * 2.0f;
		Matrix proj = Matrix::perspective(deg_to_rad(fov), 1.0f, 0.1f, light.range);
		return view * proj;
	}

	// Point lights not implemented (requires cubemap)
	return Matrix::identity;
}

Vector3 VexRenderer::_compute_scene_center(const RenderScene& capture) {
	const auto& entities = capture.get_entities();
	if (entities.size() == 0)
		return Vector3::zero;

	Vector3 sum = Vector3::zero;
	for (const auto& entity : entities) {
		sum += entity.transform.position;
	}
	return sum / static_cast<float>(entities.size());
}

float VexRenderer::_compute_scene_radius(const RenderScene& capture, const Vector3& center) {
	const auto& entities = capture.get_entities();
	float maxDist = 10.0f;

	for (const auto& entity : entities) {
		float dist = center.distance(entity.transform.position);
		// TODO: Add mesh bounding sphere radius
		maxDist = std::max(maxDist, dist + 10.0f);
	}
	return maxDist;
}

Matrix VexRenderer::_compute_normal_matrix(const Matrix& modelMatrix) {
	Matrix inv = modelMatrix.inverse();
	return inv.transposed();
}

} //namespace feather
