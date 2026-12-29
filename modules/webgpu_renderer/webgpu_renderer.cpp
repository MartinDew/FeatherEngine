module;

#include <SDL3/SDL_video.h>
#include <webgpu/webgpu.h>
#include <webgpu/wgpu.h>

#include <cstddef>

#include <raw_resources/shaders/webgpu_forward.slang.gen.h>

module feather.webgpu_renderer;

import std.compat;
import feather.core;
import feather.rendering;

namespace feather {

namespace {

// Owns one reference to a WebGPU object.
template <typename T, auto RELEASE>
struct HandleRelease {
	using pointer = T;
	void operator()(T handle) const { RELEASE(handle); }
};
template <typename T, auto RELEASE>
using Handle = std::unique_ptr<std::remove_pointer_t<T>, HandleRelease<T, RELEASE>>;

using InstanceHandle = Handle<WGPUInstance, &wgpuInstanceRelease>;
using SurfaceHandle = Handle<WGPUSurface, &wgpuSurfaceRelease>;
using AdapterHandle = Handle<WGPUAdapter, &wgpuAdapterRelease>;
using DeviceHandle = Handle<WGPUDevice, &wgpuDeviceRelease>;
using QueueHandle = Handle<WGPUQueue, &wgpuQueueRelease>;
using ShaderHandle = Handle<WGPUShaderModule, &wgpuShaderModuleRelease>;
using PipelineLayoutHandle = Handle<WGPUPipelineLayout, &wgpuPipelineLayoutRelease>;
using PipelineHandle = Handle<WGPURenderPipeline, &wgpuRenderPipelineRelease>;
using BindGroupLayoutHandle = Handle<WGPUBindGroupLayout, &wgpuBindGroupLayoutRelease>;
using BindGroupHandle = Handle<WGPUBindGroup, &wgpuBindGroupRelease>;
using BufferHandle = Handle<WGPUBuffer, &wgpuBufferRelease>;
using TextureHandle = Handle<WGPUTexture, &wgpuTextureRelease>;
using TextureViewHandle = Handle<WGPUTextureView, &wgpuTextureViewRelease>;
using SamplerHandle = Handle<WGPUSampler, &wgpuSamplerRelease>;
using EncoderHandle = Handle<WGPUCommandEncoder, &wgpuCommandEncoderRelease>;
using PassHandle = Handle<WGPURenderPassEncoder, &wgpuRenderPassEncoderRelease>;
using CommandsHandle = Handle<WGPUCommandBuffer, &wgpuCommandBufferRelease>;

constexpr size_t MAX_LIGHTS = 16;
constexpr WGPUTextureFormat DEPTH_FORMAT = WGPUTextureFormat_Depth24Plus;

// The bind groups of webgpu_forward.slang.
constexpr uint32_t UNIFORM_GROUP = 0;
constexpr uint32_t TEXTURE_GROUP = 1;

// The std140 uniform block of webgpu_forward.slang, which explains why there is only one.
struct LightUniforms {
	Vector3f position;
	float type;
	Vector3f direction;
	float spot_angle_cos;
	Vector3f color;
	float range;
};

struct FrameUniforms {
	Matrix4x4f view_proj;
	Vector3f camera_position;
	uint32_t light_count;
	LightUniforms lights[MAX_LIGHTS];
};

struct ObjectUniforms {
	Matrix4x4f model;
	Matrix4x4f normal_matrix;
	Color base_color_factor;
	Vector3f emissive_factor;
	float metallic_factor;
	float roughness_factor;
	float _padding[3] {};
};

struct DrawUniforms {
	FrameUniforms frame;
	ObjectUniforms object;
};

static_assert(sizeof(LightUniforms) == 48);
static_assert(sizeof(FrameUniforms) == 80 + 48 * MAX_LIGHTS);
static_assert(sizeof(ObjectUniforms) == 176);
static_assert(sizeof(DrawUniforms) == sizeof(FrameUniforms) + sizeof(ObjectUniforms));

struct MeshBuffers {
	BufferHandle vertex_buffer;
	BufferHandle index_buffer;
	uint32_t index_count = 0;
};

struct Draw {
	const MeshBuffers* mesh;
	WGPUBindGroup texture;
};

WGPUStringView to_wgpu_string(std::string_view text) {
	return { .data = text.data(), .length = text.size() };
}

std::string_view to_string_view(WGPUStringView text) {
	if (!text.data)
		return {};
	return text.length == WGPU_STRLEN ? std::string_view(text.data) : std::string_view(text.data, text.length);
}

std::string_view get_backend_name(WGPUBackendType backend) {
	switch (backend) {
	case WGPUBackendType_Vulkan:
		return "Vulkan";
	case WGPUBackendType_D3D12:
		return "DX12";
	case WGPUBackendType_OpenGL:
	case WGPUBackendType_OpenGLES:
		return "OpenGL";
	default:
		return "an unknown backend";
	}
}

WGPUTextureFormat to_wgpu_format(TextureFormat format) {
	switch (format) {
	case TextureFormat::R8_UNORM:
		return WGPUTextureFormat_R8Unorm;
	case TextureFormat::RG8_UNORM:
		return WGPUTextureFormat_RG8Unorm;
	case TextureFormat::RGBA8_SRGB:
		return WGPUTextureFormat_RGBA8UnormSrgb;
	case TextureFormat::R16_FLOAT:
		return WGPUTextureFormat_R16Float;
	case TextureFormat::RG16_FLOAT:
		return WGPUTextureFormat_RG16Float;
	case TextureFormat::RGBA16_FLOAT:
		return WGPUTextureFormat_RGBA16Float;
	case TextureFormat::R32_FLOAT:
		return WGPUTextureFormat_R32Float;
	case TextureFormat::RG32_FLOAT:
		return WGPUTextureFormat_RG32Float;
	case TextureFormat::RGBA32_FLOAT:
		return WGPUTextureFormat_RGBA32Float;
	default:
		return WGPUTextureFormat_RGBA8Unorm;
	}
}

bool is_float32(TextureFormat format) {
	return format == TextureFormat::R32_FLOAT || format == TextureFormat::RG32_FLOAT ||
			format == TextureFormat::RGBA32_FLOAT;
}

// Texture only exposes its size as reflected properties.
uint32_t get_texture_dimension(Texture& texture, StaticString name) {
	for (const auto& property : ClassDB::get_class_info(Texture::get_class_static())->properties) {
		if (property.name == name)
			return property.getter(&texture).as<uint32_t>().value_or(0);
	}
	return 0;
}

// The file deployed next to the executable can be edited without a rebuild; the embedded copy covers its absence.
WgslSource load_shader_source() {
	const Path directory = "engine://shaders";
	const std::optional<String> file = FileSystem::get()->read_text(directory / "webgpu_forward.slang");
	const auto* embedded = reinterpret_cast<const char*>(shaders_webgpu_forward_slang.data());
	return {
		.name = "webgpu_forward",
		.code = std::string(file ? std::string_view(*file) : std::string_view(embedded)),
		.include_directory = FileSystem::get()->to_disk_path(directory).string(),
	};
}

// By default wgpu-native validates indirect draws with a compute shader, which it fails to compile on drivers that
// list GL_ARB_compute_shader below OpenGL 4.3. Any explicit flag turns that off, and nothing here has labels.
InstanceHandle create_instance() {
	const WGPUInstanceExtras extras {
		.chain = { .sType = static_cast<WGPUSType>(WGPUSType_InstanceExtras) },
		.flags = WGPUInstanceFlag_DiscardHalLabels,
	};
	const WGPUInstanceDescriptor descriptor { .nextInChain = &extras.chain };
	return InstanceHandle(wgpuCreateInstance(&descriptor));
}

SurfaceHandle create_surface(WGPUInstance instance, SDL_Window* window) {
	const SDL_PropertiesID properties = SDL_GetWindowProperties(window);
	const auto get_pointer = [properties](const char* name) {
		return SDL_GetPointerProperty(properties, name, nullptr);
	};
	const auto create = [instance](const WGPUChainedStruct& source) {
		const WGPUSurfaceDescriptor descriptor { .nextInChain = &source };
		return SurfaceHandle(wgpuInstanceCreateSurface(instance, &descriptor));
	};

	if (void* hwnd = get_pointer(SDL_PROP_WINDOW_WIN32_HWND_POINTER)) {
		const WGPUSurfaceSourceWindowsHWND source {
			.chain = { .sType = WGPUSType_SurfaceSourceWindowsHWND },
			.hinstance = get_pointer(SDL_PROP_WINDOW_WIN32_INSTANCE_POINTER),
			.hwnd = hwnd,
		};
		return create(source.chain);
	}
	if (void* wayland_surface = get_pointer(SDL_PROP_WINDOW_WAYLAND_SURFACE_POINTER)) {
		const WGPUSurfaceSourceWaylandSurface source {
			.chain = { .sType = WGPUSType_SurfaceSourceWaylandSurface },
			.display = get_pointer(SDL_PROP_WINDOW_WAYLAND_DISPLAY_POINTER),
			.surface = wayland_surface,
		};
		return create(source.chain);
	}
	if (void* x11_display = get_pointer(SDL_PROP_WINDOW_X11_DISPLAY_POINTER)) {
		const WGPUSurfaceSourceXlibWindow source {
			.chain = { .sType = WGPUSType_SurfaceSourceXlibWindow },
			.display = x11_display,
			.window = static_cast<uint64_t>(SDL_GetNumberProperty(properties, SDL_PROP_WINDOW_X11_WINDOW_NUMBER, 0)),
		};
		return create(source.chain);
	}
	return nullptr;
}

} //namespace

// Members release in reverse order, so everything goes before the device it was made from.
struct WebGpuRenderer::Gpu {
	InstanceHandle instance;
	SurfaceHandle surface;
	AdapterHandle adapter;
	DeviceHandle device;
	QueueHandle queue;

	WGPULimits limits {};
	// WebGPU reports failures here and hands out invalid objects, never null ones.
	bool had_error = false;
	bool can_filter_float32 = false;

	WGPUTextureFormat surface_format = WGPUTextureFormat_Undefined;
	uint32_t width = 0;
	uint32_t height = 0;
	TextureViewHandle depth_view;

	BindGroupLayoutHandle uniform_layout;
	BindGroupLayoutHandle texture_layout;
	PipelineHandle pipeline;

	// One DrawUniforms every uniform_stride bytes, selected per draw with a dynamic offset.
	BufferHandle uniform_buffer;
	size_t draw_capacity = 0;
	size_t uniform_stride = 0;
	BindGroupHandle uniform_group;

	SamplerHandle sampler;
	BindGroupHandle white_texture;

	std::unordered_map<std::shared_ptr<MeshData>, MeshBuffers> mesh_cache;
	std::unordered_map<Ref<Texture>, BindGroupHandle> texture_cache;

	// Kept between frames to reuse their memory.
	std::vector<Draw> draws;
	std::vector<std::byte> uniform_data;

	bool warned_light_count = false;
	bool warned_custom_shader = false;
	bool warned_texture = false;

	explicit Gpu(SDL_Window* window);

	void create_device();
	void create_pipeline();
	ShaderHandle create_shader(const std::string& wgsl);
	BufferHandle create_buffer(WGPUBufferUsage usage, size_t size, const void* data = nullptr);
	BindGroupHandle create_texture(
			uint32_t texture_width,
			uint32_t texture_height,
			TextureFormat format,
			const uint8_t* pixels
	);

	void configure_surface(uint32_t new_width, uint32_t new_height);
	void reserve_draws(size_t count);
	FrameUniforms get_frame_uniforms(const RenderScene& scene);
	void upload_draws(const RenderScene& scene);
	void draw(WGPUTextureView target);
	const MeshBuffers& get_or_create_mesh(const std::shared_ptr<MeshData>& mesh);
	WGPUBindGroup get_or_create_texture(const Ref<Texture>& texture);
	void free_unused_resources();
};

WebGpuRenderer::Gpu::Gpu(SDL_Window* window) : instance(create_instance()) {
	fassert(instance != nullptr, "WebGPU could not be initialized");
	surface = create_surface(instance.get(), window);
	fassert(surface != nullptr, "WebGPU cannot draw to this kind of window");
	create_device();
	create_pipeline();

	const size_t alignment = limits.minUniformBufferOffsetAlignment;
	uniform_stride = (sizeof(DrawUniforms) + alignment - 1) / alignment * alignment;
	reserve_draws(64);

	const WGPUSamplerDescriptor sampler_descriptor {
		.addressModeU = WGPUAddressMode_Repeat,
		.addressModeV = WGPUAddressMode_Repeat,
		.addressModeW = WGPUAddressMode_Repeat,
		.magFilter = WGPUFilterMode_Linear,
		.minFilter = WGPUFilterMode_Linear,
		.maxAnisotropy = 1,
	};
	sampler.reset(wgpuDeviceCreateSampler(device.get(), &sampler_descriptor));

	constexpr std::array<uint8_t, 4> white { 255, 255, 255, 255 };
	white_texture = create_texture(1, 1, TextureFormat::RGBA8_UNORM, white.data());
}

void WebGpuRenderer::Gpu::create_device() {
	// wgpu-native runs both request callbacks before the request returns.
	const WGPURequestAdapterOptions options {
		.powerPreference = WGPUPowerPreference_HighPerformance,
		.compatibleSurface = surface.get(),
	};
	const WGPURequestAdapterCallbackInfo on_adapter {
		.mode = WGPUCallbackMode_AllowSpontaneous,
		.callback =
				[](WGPURequestAdapterStatus, WGPUAdapter result, WGPUStringView, void* self, void*) {
					static_cast<Gpu*>(self)->adapter.reset(result);
				},
		.userdata1 = this,
	};
	wgpuInstanceRequestAdapter(instance.get(), &options, on_adapter);
	fassert(adapter != nullptr, "WebGPU needs Vulkan, DX12, OpenGL 3.3 or OpenGL ES 3.0, and found none of them");

	// WebGPU's default limits are above what OpenGL 3.3 GPUs offer, so the adapter's own are requested.
	wgpuAdapterGetLimits(adapter.get(), &limits);
	limits.nextInChain = nullptr;
	constexpr WGPUFeatureName float32_filterable = WGPUFeatureName_Float32Filterable;
	can_filter_float32 = wgpuAdapterHasFeature(adapter.get(), float32_filterable);

	const WGPUDeviceDescriptor descriptor {
		.requiredFeatureCount = can_filter_float32 ? size_t { 1 } : size_t { 0 },
		.requiredFeatures = &float32_filterable,
		.requiredLimits = &limits,
		.uncapturedErrorCallbackInfo = {
			.callback =
					[](WGPUDevice const*, WGPUErrorType, WGPUStringView message, void* self, void*) {
						static_cast<Gpu*>(self)->had_error = true;
						std::println(std::cerr, "error: WebGPU: {}", to_string_view(message));
					},
					.userdata1 = this,
		},
	};
	std::string error;
	const WGPURequestDeviceCallbackInfo on_device {
		.mode = WGPUCallbackMode_AllowSpontaneous,
		.callback =
				[](WGPURequestDeviceStatus, WGPUDevice result, WGPUStringView message, void* self, void* error) {
					static_cast<Gpu*>(self)->device.reset(result);
					*static_cast<std::string*>(error) = to_string_view(message);
				},
		.userdata1 = this,
		.userdata2 = &error,
	};
	wgpuAdapterRequestDevice(adapter.get(), &descriptor, on_device);
	fassert(device != nullptr, std::format("WebGPU could not open the GPU: {}", error));
	queue.reset(wgpuDeviceGetQueue(device.get()));

	WGPUAdapterInfo info {};
	wgpuAdapterGetInfo(adapter.get(), &info);
	std::println(
			"WebGpuRenderer: {} on {} ({})",
			get_backend_name(info.backendType),
			to_string_view(info.device),
			to_string_view(info.description)
	);
	wgpuAdapterInfoFreeMembers(info);

	// The shader's output is stored as is, so a format that would encode it to sRGB is only the last resort.
	WGPUSurfaceCapabilities capabilities {};
	wgpuSurfaceGetCapabilities(surface.get(), adapter.get(), &capabilities);
	const std::span formats(capabilities.formats, capabilities.formatCount);
	fassert(!formats.empty(), "WebGPU cannot draw to this window");
	const auto format = std::ranges::find_if(formats, [](WGPUTextureFormat candidate) {
		return candidate == WGPUTextureFormat_BGRA8Unorm || candidate == WGPUTextureFormat_RGBA8Unorm;
	});
	surface_format = format != formats.end() ? *format : formats.front();
	wgpuSurfaceCapabilitiesFreeMembers(capabilities);
}

ShaderHandle WebGpuRenderer::Gpu::create_shader(const std::string& wgsl) {
	const WGPUShaderSourceWGSL source {
		.chain = { .sType = WGPUSType_ShaderSourceWGSL },
		.code = to_wgpu_string(wgsl),
	};
	const WGPUShaderModuleDescriptor descriptor { .nextInChain = &source.chain };
	return ShaderHandle(wgpuDeviceCreateShaderModule(device.get(), &descriptor));
}

void WebGpuRenderer::Gpu::create_pipeline() {
	const WgslSource source = load_shader_source();
	const std::expected<WgslShader, std::string> wgsl = compile_slang_to_wgsl(source);
	if (!wgsl)
		fassert(false, std::format("WebGPU shader failed to compile: {}", wgsl.error()));
	const ShaderHandle vertex_shader = create_shader(wgsl->vertex);
	const ShaderHandle pixel_shader = create_shader(wgsl->pixel);

	const std::array<WGPUBindGroupLayoutEntry, 1> uniform_entries { {
			{
					.binding = 0,
					.visibility = WGPUShaderStage_Vertex | WGPUShaderStage_Fragment,
					.buffer = {
							.type = WGPUBufferBindingType_Uniform,
							.hasDynamicOffset = true,
							.minBindingSize = sizeof(DrawUniforms),
					},
			},
	} };
	const std::array<WGPUBindGroupLayoutEntry, 2> texture_entries { {
			{
					.binding = 0,
					.visibility = WGPUShaderStage_Fragment,
					.texture = {
							.sampleType = WGPUTextureSampleType_Float,
							.viewDimension = WGPUTextureViewDimension_2D,
					},
			},
			{
					.binding = 1,
					.visibility = WGPUShaderStage_Fragment,
					.sampler = { .type = WGPUSamplerBindingType_Filtering },
			},
	} };
	const auto create_layout = [this](std::span<const WGPUBindGroupLayoutEntry> entries) {
		const WGPUBindGroupLayoutDescriptor descriptor { .entryCount = entries.size(), .entries = entries.data() };
		return BindGroupLayoutHandle(wgpuDeviceCreateBindGroupLayout(device.get(), &descriptor));
	};
	uniform_layout = create_layout(uniform_entries);
	texture_layout = create_layout(texture_entries);

	const std::array<WGPUBindGroupLayout, 2> group_layouts { uniform_layout.get(), texture_layout.get() };
	const WGPUPipelineLayoutDescriptor layout_descriptor {
		.bindGroupLayoutCount = group_layouts.size(),
		.bindGroupLayouts = group_layouts.data(),
	};
	const PipelineLayoutHandle layout(wgpuDeviceCreatePipelineLayout(device.get(), &layout_descriptor));

	const std::array<WGPUVertexAttribute, 3> attributes { {
			{ .format = WGPUVertexFormat_Float32x3, .offset = offsetof(Vertex, position), .shaderLocation = 0 },
			{ .format = WGPUVertexFormat_Float32x3, .offset = offsetof(Vertex, normal), .shaderLocation = 1 },
			{ .format = WGPUVertexFormat_Float32x2, .offset = offsetof(Vertex, uv), .shaderLocation = 2 },
	} };
	const WGPUVertexBufferLayout vertex_layout {
		.stepMode = WGPUVertexStepMode_Vertex,
		.arrayStride = sizeof(Vertex),
		.attributeCount = attributes.size(),
		.attributes = attributes.data(),
	};
	const WGPUColorTargetState color_target { .format = surface_format, .writeMask = WGPUColorWriteMask_All };
	const WGPUFragmentState fragment {
		.module = pixel_shader.get(),
		.entryPoint = to_wgpu_string(source.pixel_entry),
		.targetCount = 1,
		.targets = &color_target,
	};
	const WGPUDepthStencilState depth {
		.format = DEPTH_FORMAT,
		.depthWriteEnabled = WGPUOptionalBool_True,
		.depthCompare = WGPUCompareFunction_Less,
	};
	const WGPURenderPipelineDescriptor descriptor {
		.layout = layout.get(),
		.vertex = {
			.module = vertex_shader.get(),
			.entryPoint = to_wgpu_string(source.vertex_entry),
			.bufferCount = 1,
			.buffers = &vertex_layout,
		},
		.primitive = {
			.topology = WGPUPrimitiveTopology_TriangleList,
			.frontFace = WGPUFrontFace_CCW,
			.cullMode = WGPUCullMode_Back,
		},
		.depthStencil = &depth,
		.multisample = { .count = 1, .mask = ~0u },
		.fragment = &fragment,
	};
	pipeline.reset(wgpuDeviceCreateRenderPipeline(device.get(), &descriptor));
	fassert(!had_error, "WebGPU could not create the forward pipeline");
}

BufferHandle WebGpuRenderer::Gpu::create_buffer(WGPUBufferUsage usage, size_t size, const void* data) {
	const WGPUBufferDescriptor descriptor { .usage = usage | WGPUBufferUsage_CopyDst, .size = size };
	BufferHandle buffer(wgpuDeviceCreateBuffer(device.get(), &descriptor));
	if (data)
		wgpuQueueWriteBuffer(queue.get(), buffer.get(), 0, data, size);
	return buffer;
}

BindGroupHandle WebGpuRenderer::Gpu::create_texture(
		uint32_t texture_width,
		uint32_t texture_height,
		TextureFormat format,
		const uint8_t* pixels
) {
	const WGPUExtent3D size { .width = texture_width, .height = texture_height, .depthOrArrayLayers = 1 };
	const WGPUTextureDescriptor descriptor {
		.usage = WGPUTextureUsage_TextureBinding | WGPUTextureUsage_CopyDst,
		.dimension = WGPUTextureDimension_2D,
		.size = size,
		.format = to_wgpu_format(format),
		.mipLevelCount = 1,
		.sampleCount = 1,
	};
	const TextureHandle texture(wgpuDeviceCreateTexture(device.get(), &descriptor));

	const uint32_t row_size = texture_width * static_cast<uint32_t>(Texture::get_bytes_per_pixel(format));
	const WGPUTexelCopyTextureInfo destination { .texture = texture.get(), .aspect = WGPUTextureAspect_All };
	const WGPUTexelCopyBufferLayout layout { .bytesPerRow = row_size, .rowsPerImage = texture_height };
	wgpuQueueWriteTexture(queue.get(), &destination, pixels, size_t { row_size } * texture_height, &layout, &size);

	// The bind group keeps the texture alive.
	const TextureViewHandle view(wgpuTextureCreateView(texture.get(), nullptr));
	const std::array<WGPUBindGroupEntry, 2> entries { {
			{ .binding = 0, .textureView = view.get() },
			{ .binding = 1, .sampler = sampler.get() },
	} };
	const WGPUBindGroupDescriptor group {
		.layout = texture_layout.get(),
		.entryCount = entries.size(),
		.entries = entries.data(),
	};
	return BindGroupHandle(wgpuDeviceCreateBindGroup(device.get(), &group));
}

void WebGpuRenderer::Gpu::configure_surface(uint32_t new_width, uint32_t new_height) {
	width = new_width;
	height = new_height;
	const WGPUSurfaceConfiguration configuration {
		.device = device.get(),
		.format = surface_format,
		.usage = WGPUTextureUsage_RenderAttachment,
		.width = width,
		.height = height,
		.alphaMode = WGPUCompositeAlphaMode_Auto,
		.presentMode = WGPUPresentMode_Fifo,
	};
	wgpuSurfaceConfigure(surface.get(), &configuration);

	const WGPUTextureDescriptor descriptor {
		.usage = WGPUTextureUsage_RenderAttachment,
		.dimension = WGPUTextureDimension_2D,
		.size = { .width = width, .height = height, .depthOrArrayLayers = 1 },
		.format = DEPTH_FORMAT,
		.mipLevelCount = 1,
		.sampleCount = 1,
	};
	const TextureHandle depth(wgpuDeviceCreateTexture(device.get(), &descriptor));
	depth_view.reset(wgpuTextureCreateView(depth.get(), nullptr));
}

void WebGpuRenderer::Gpu::reserve_draws(size_t count) {
	if (count <= draw_capacity)
		return;
	draw_capacity = std::bit_ceil(count);
	uniform_buffer = create_buffer(WGPUBufferUsage_Uniform, draw_capacity * uniform_stride);

	const WGPUBindGroupEntry entry { .binding = 0, .buffer = uniform_buffer.get(), .size = sizeof(DrawUniforms) };
	const WGPUBindGroupDescriptor descriptor {
		.layout = uniform_layout.get(),
		.entryCount = 1,
		.entries = &entry,
	};
	uniform_group.reset(wgpuDeviceCreateBindGroup(device.get(), &descriptor));
}

WGPUBindGroup WebGpuRenderer::Gpu::get_or_create_texture(const Ref<Texture>& texture) {
	if (!texture || !texture->is_loaded())
		return white_texture.get();
	if (auto it = texture_cache.find(texture); it != texture_cache.end())
		return it->second.get();

	const uint32_t texture_width = get_texture_dimension(*texture, "width"_ss);
	const uint32_t texture_height = get_texture_dimension(*texture, "height"_ss);
	const TextureFormat format = texture->get_format();
	const auto& pixels = texture->get_pixel_data();
	const size_t expected_size = size_t { texture_width } * texture_height * Texture::get_bytes_per_pixel(format);
	if (expected_size == 0 || pixels.size() < expected_size)
		return white_texture.get();

	if (std::max(texture_width, texture_height) > limits.maxTextureDimension2D ||
		(is_float32(format) && !can_filter_float32))
	{
		if (!warned_texture) {
			warned_texture = true;
			std::println(
					std::cerr,
					"warning: WebGpuRenderer draws textures this GPU cannot sample, by size or format, as white"
			);
		}
		return white_texture.get();
	}

	return texture_cache.emplace(texture, create_texture(texture_width, texture_height, format, pixels.data()))
			.first->second.get();
}

const MeshBuffers& WebGpuRenderer::Gpu::get_or_create_mesh(const std::shared_ptr<MeshData>& mesh) {
	if (auto it = mesh_cache.find(mesh); it != mesh_cache.end())
		return it->second;

	const std::span<const Vertex> vertices(mesh->get_vertices());
	const std::span<const Index> indices(mesh->get_indices());
	MeshBuffers buffers;
	// WebGPU cannot bind empty buffers, so a mesh without geometry keeps an index count of 0 and is not drawn.
	if (!vertices.empty() && !indices.empty()) {
		buffers.vertex_buffer = create_buffer(WGPUBufferUsage_Vertex, vertices.size_bytes(), vertices.data());
		buffers.index_buffer = create_buffer(WGPUBufferUsage_Index, indices.size_bytes(), indices.data());
		buffers.index_count = static_cast<uint32_t>(indices.size());
	}
	return mesh_cache.emplace(mesh, std::move(buffers)).first->second;
}

// The caches own their keys, so an entry only the cache still refers to can never be drawn again.
void WebGpuRenderer::Gpu::free_unused_resources() {
	std::erase_if(mesh_cache, [](const auto& entry) { return entry.first.use_count() == 1; });
	std::erase_if(texture_cache, [](const auto& entry) { return entry.first->get_reference_count() == 1; });
}

FrameUniforms WebGpuRenderer::Gpu::get_frame_uniforms(const RenderScene& scene) {
	const Transform& camera = scene.get_camera_transform();
	const Matrix view = camera.to_matrix_no_scale().inverse();

	FrameUniforms frame {};
	frame.view_proj = view * scene.get_camera_projection().get_matrix();
	frame.camera_position = camera.position;

	const auto& lights = scene.get_lights();
	if (lights.size() > MAX_LIGHTS && !warned_light_count) {
		warned_light_count = true;
		std::println(std::cerr, "warning: WebGpuRenderer draws {} lights, the scene has {}", MAX_LIGHTS, lights.size());
	}
	frame.light_count = static_cast<uint32_t>(std::min(lights.size(), MAX_LIGHTS));
	for (size_t i = 0; i < frame.light_count; ++i) {
		const Light& light = lights[i];
		frame.lights[i] = {
			.position = light.position,
			.type = static_cast<float>(std::to_underlying(light.type)),
			.direction = light.direction,
			.spot_angle_cos = std::cos(deg_to_rad(light.spot_angle)),
			.color = Vector3f(light.color.r, light.color.g, light.color.b) * light.intensity,
			.range = light.range,
		};
	}
	return frame;
}

// Fills draws, whose order is that of the uniforms in uniform_buffer.
void WebGpuRenderer::Gpu::upload_draws(const RenderScene& scene) {
	DrawUniforms uniforms { .frame = get_frame_uniforms(scene), .object = {} };
	draws.clear();
	uniform_data.clear();
	for (const RenderScene::EntityRender& entity : scene.get_entities()) {
		if (!entity.triangle_mesh)
			continue;
		const MeshBuffers& mesh = get_or_create_mesh(entity.triangle_mesh);
		if (mesh.index_count == 0)
			continue;

		if (!warned_custom_shader && object_cast<const ShaderMaterial>(entity.material.get())) {
			warned_custom_shader = true;
			std::println(std::cerr, "warning: WebGpuRenderer draws ShaderMaterial as the standard material");
		}
		static PBRMaterial default_material;
		const PBRMaterial* material = object_cast<const PBRMaterial>(entity.material.get());
		if (!material)
			material = &default_material;

		const Matrix model = entity.transform.to_matrix_with_scale();
		const Color emissive = material->get_emissive_factor();
		uniforms.object = {
			.model = model,
			.normal_matrix = model.inverse().transposed(),
			.base_color_factor = material->get_base_color_factor(),
			.emissive_factor = Vector3f(emissive.r, emissive.g, emissive.b),
			// As in VexRenderer, whose default metallic/roughness texture has no metalness.
			.metallic_factor = material->get_metallic_roughness_texture() ? material->get_metallic_factor() : 0.0f,
			.roughness_factor = material->get_roughness_factor(),
		};
		uniform_data.resize(uniform_data.size() + uniform_stride);
		std::memcpy(uniform_data.data() + draws.size() * uniform_stride, &uniforms, sizeof(uniforms));
		draws.push_back({ &mesh, get_or_create_texture(material->get_base_color_texture()) });
	}

	if (draws.empty())
		return;
	reserve_draws(draws.size());
	wgpuQueueWriteBuffer(queue.get(), uniform_buffer.get(), 0, uniform_data.data(), uniform_data.size());
}

void WebGpuRenderer::Gpu::draw(WGPUTextureView target) {
	const EncoderHandle encoder(wgpuDeviceCreateCommandEncoder(device.get(), nullptr));
	const WGPURenderPassColorAttachment color {
		.view = target,
		.depthSlice = WGPU_DEPTH_SLICE_UNDEFINED,
		.loadOp = WGPULoadOp_Clear,
		.storeOp = WGPUStoreOp_Store,
		.clearValue = { .r = 0.0, .g = 0.0, .b = 0.0, .a = 1.0 },
	};
	const WGPURenderPassDepthStencilAttachment depth {
		.view = depth_view.get(),
		.depthLoadOp = WGPULoadOp_Clear,
		.depthStoreOp = WGPUStoreOp_Discard,
		.depthClearValue = 1.0f,
	};
	const WGPURenderPassDescriptor descriptor {
		.colorAttachmentCount = 1,
		.colorAttachments = &color,
		.depthStencilAttachment = &depth,
	};
	const PassHandle pass(wgpuCommandEncoderBeginRenderPass(encoder.get(), &descriptor));
	wgpuRenderPassEncoderSetPipeline(pass.get(), pipeline.get());
	for (size_t i = 0; i < draws.size(); ++i) {
		const auto& [mesh, texture] = draws[i];
		const auto uniform_offset = static_cast<uint32_t>(i * uniform_stride);
		wgpuRenderPassEncoderSetBindGroup(pass.get(), UNIFORM_GROUP, uniform_group.get(), 1, &uniform_offset);
		wgpuRenderPassEncoderSetBindGroup(pass.get(), TEXTURE_GROUP, texture, 0, nullptr);
		wgpuRenderPassEncoderSetVertexBuffer(pass.get(), 0, mesh->vertex_buffer.get(), 0, WGPU_WHOLE_SIZE);
		wgpuRenderPassEncoderSetIndexBuffer(
				pass.get(), mesh->index_buffer.get(), WGPUIndexFormat_Uint32, 0, WGPU_WHOLE_SIZE
		);
		wgpuRenderPassEncoderDrawIndexed(pass.get(), mesh->index_count, 1, 0, 0, 0);
	}
	wgpuRenderPassEncoderEnd(pass.get());

	const CommandsHandle commands(wgpuCommandEncoderFinish(encoder.get(), nullptr));
	const WGPUCommandBuffer submitted = commands.get();
	wgpuQueueSubmit(queue.get(), 1, &submitted);
}

WebGpuRenderer::WebGpuRenderer() : _gpu(std::make_unique<Gpu>(_extract_internal_window(*_window))) {}

WebGpuRenderer::~WebGpuRenderer() = default;

void WebGpuRenderer::_render_scene(const RenderScene capture) {
	const auto width = static_cast<uint32_t>(std::max(_window->properties.width, 0));
	const auto height = static_cast<uint32_t>(std::max(_window->properties.height, 0));
	// A minimized window has no surface to draw to.
	if (width == 0 || height == 0)
		return;
	if (width != _gpu->width || height != _gpu->height)
		_gpu->configure_surface(width, height);

	WGPUSurfaceTexture current {};
	wgpuSurfaceGetCurrentTexture(_gpu->surface.get(), &current);
	const TextureHandle texture(current.texture);
	if (current.status != WGPUSurfaceGetCurrentTextureStatus_SuccessOptimal &&
		current.status != WGPUSurfaceGetCurrentTextureStatus_SuccessSuboptimal)
	{
		// A size of 0 never matches the window's, so the next frame configures the surface again.
		if (current.status != WGPUSurfaceGetCurrentTextureStatus_Timeout)
			_gpu->width = 0;
		return;
	}

	_gpu->upload_draws(capture);
	const TextureViewHandle target(wgpuTextureCreateView(texture.get(), nullptr));
	_gpu->draw(target.get());
	wgpuSurfacePresent(_gpu->surface.get());
	_gpu->free_unused_resources();
}

} //namespace feather
