module;

#include <SDL3/SDL_opengl.h>
#include <SDL3/SDL_render.h>
#include <SDL3/SDL_video.h>

#include <cstddef>

#include <raw_resources/shaders/compatibility.slang.gen.h>

module feather.compatibility_renderer;

import std.compat;
import feather.core;
import feather.rendering;

namespace feather {

// Every OpenGL function the renderer calls, all part of both OpenGL 3.3 and OpenGL ES 3.0.
#define FEATHER_GL_FUNCTIONS(X)                                                                                        \
	X(decltype(&::glBindTexture), BindTexture)                                                                         \
	X(decltype(&::glClear), Clear)                                                                                     \
	X(decltype(&::glClearColor), ClearColor)                                                                           \
	X(decltype(&::glDeleteTextures), DeleteTextures)                                                                   \
	X(decltype(&::glDrawElements), DrawElements)                                                                       \
	X(decltype(&::glEnable), Enable)                                                                                   \
	X(decltype(&::glGenTextures), GenTextures)                                                                         \
	X(decltype(&::glGetString), GetString)                                                                             \
	X(decltype(&::glPixelStorei), PixelStorei)                                                                         \
	X(decltype(&::glTexImage2D), TexImage2D)                                                                           \
	X(decltype(&::glTexParameteri), TexParameteri)                                                                     \
	X(decltype(&::glViewport), Viewport)                                                                               \
	X(PFNGLACTIVETEXTUREPROC, ActiveTexture)                                                                           \
	X(PFNGLATTACHSHADERPROC, AttachShader)                                                                             \
	X(PFNGLBINDBUFFERPROC, BindBuffer)                                                                                 \
	X(PFNGLBINDBUFFERBASEPROC, BindBufferBase)                                                                         \
	X(PFNGLBINDVERTEXARRAYPROC, BindVertexArray)                                                                       \
	X(PFNGLBUFFERDATAPROC, BufferData)                                                                                 \
	X(PFNGLCOMPILESHADERPROC, CompileShader)                                                                           \
	X(PFNGLCREATEPROGRAMPROC, CreateProgram)                                                                           \
	X(PFNGLCREATESHADERPROC, CreateShader)                                                                             \
	X(PFNGLDELETEBUFFERSPROC, DeleteBuffers)                                                                           \
	X(PFNGLDELETEPROGRAMPROC, DeleteProgram)                                                                           \
	X(PFNGLDELETESHADERPROC, DeleteShader)                                                                             \
	X(PFNGLDELETEVERTEXARRAYSPROC, DeleteVertexArrays)                                                                 \
	X(PFNGLENABLEVERTEXATTRIBARRAYPROC, EnableVertexAttribArray)                                                       \
	X(PFNGLGENBUFFERSPROC, GenBuffers)                                                                                 \
	X(PFNGLGENVERTEXARRAYSPROC, GenVertexArrays)                                                                       \
	X(PFNGLGETPROGRAMINFOLOGPROC, GetProgramInfoLog)                                                                   \
	X(PFNGLGETPROGRAMIVPROC, GetProgramiv)                                                                             \
	X(PFNGLGETSHADERINFOLOGPROC, GetShaderInfoLog)                                                                     \
	X(PFNGLGETSHADERIVPROC, GetShaderiv)                                                                               \
	X(PFNGLGETUNIFORMBLOCKINDEXPROC, GetUniformBlockIndex)                                                             \
	X(PFNGLGETUNIFORMLOCATIONPROC, GetUniformLocation)                                                                 \
	X(PFNGLLINKPROGRAMPROC, LinkProgram)                                                                               \
	X(PFNGLSHADERSOURCEPROC, ShaderSource)                                                                             \
	X(PFNGLUNIFORM1IPROC, Uniform1i)                                                                                   \
	X(PFNGLUNIFORMBLOCKBINDINGPROC, UniformBlockBinding)                                                               \
	X(PFNGLUSEPROGRAMPROC, UseProgram)                                                                                 \
	X(PFNGLVERTEXATTRIBPOINTERPROC, VertexAttribPointer)

struct CompatibilityRenderer::GlFunctions {
#define FEATHER_GL_DECLARE(type, name) type name = nullptr;
	FEATHER_GL_FUNCTIONS(FEATHER_GL_DECLARE)
#undef FEATHER_GL_DECLARE

	GlFunctions() {
#define FEATHER_GL_LOAD(type, name)                                                                                    \
	name = reinterpret_cast<type>(SDL_GL_GetProcAddress("gl" #name));                                                  \
	fassert(name != nullptr, "OpenGL function gl" #name " is missing");
		FEATHER_GL_FUNCTIONS(FEATHER_GL_LOAD)
#undef FEATHER_GL_LOAD
	}
};

namespace {

constexpr size_t MAX_LIGHTS = 16;
constexpr uint32_t FRAME_BINDING = 0;
constexpr uint32_t OBJECT_BINDING = 1;

// The std140 uniform blocks of compatibility.slang.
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

static_assert(sizeof(LightUniforms) == 48);
static_assert(sizeof(FrameUniforms) == 80 + 48 * MAX_LIGHTS);
static_assert(sizeof(ObjectUniforms) == 176);

struct GlTextureFormat {
	GLint internal_format;
	GLenum format;
	GLenum type;
	// OpenGL ES cannot filter 32-bit float textures.
	GLint filter = GL_LINEAR;
};

GlTextureFormat to_gl_format(TextureFormat format) {
	switch (format) {
	case TextureFormat::R8_UNORM:
		return { GL_R8, GL_RED, GL_UNSIGNED_BYTE };
	case TextureFormat::RG8_UNORM:
		return { GL_RG8, GL_RG, GL_UNSIGNED_BYTE };
	case TextureFormat::RGBA8_SRGB:
		return { GL_SRGB8_ALPHA8, GL_RGBA, GL_UNSIGNED_BYTE };
	case TextureFormat::R16_FLOAT:
		return { GL_R16F, GL_RED, GL_HALF_FLOAT };
	case TextureFormat::RG16_FLOAT:
		return { GL_RG16F, GL_RG, GL_HALF_FLOAT };
	case TextureFormat::RGBA16_FLOAT:
		return { GL_RGBA16F, GL_RGBA, GL_HALF_FLOAT };
	case TextureFormat::R32_FLOAT:
		return { GL_R32F, GL_RED, GL_FLOAT, GL_NEAREST };
	case TextureFormat::RG32_FLOAT:
		return { GL_RG32F, GL_RG, GL_FLOAT, GL_NEAREST };
	case TextureFormat::RGBA32_FLOAT:
		return { GL_RGBA32F, GL_RGBA, GL_FLOAT, GL_NEAREST };
	default:
		return { GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE };
	}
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
SlangSource load_shader_source() {
	const Path directory = "engine://shaders";
	const std::optional<String> file = FileSystem::get()->read_text(directory / "compatibility.slang");
	const auto* embedded = reinterpret_cast<const char*>(shaders_compatibility_slang.data());
	return {
		.name = "compatibility",
		.code = std::string(file ? std::string_view(*file) : std::string_view(embedded)),
		.include_directory = FileSystem::get()->to_disk_path(directory).string(),
	};
}

} //namespace

CompatibilityRenderer::CompatibilityRenderer() : _sdl_window(_extract_internal_window(*_window)) {
	_create_context();
	_gl = std::make_unique<GlFunctions>();
	std::println(
			"CompatibilityRenderer: {} on {}",
			reinterpret_cast<const char*>(_gl->GetString(GL_VERSION)),
			reinterpret_cast<const char*>(_gl->GetString(GL_RENDERER))
	);
	SDL_GL_SetSwapInterval(1);

	_create_program();
	_gl->GenBuffers(1, &_frame_buffer);
	_gl->GenBuffers(1, &_object_buffer);
	_gl->BindBufferBase(GL_UNIFORM_BUFFER, FRAME_BINDING, _frame_buffer);
	_gl->BindBufferBase(GL_UNIFORM_BUFFER, OBJECT_BINDING, _object_buffer);

	constexpr std::array<uint8_t, 4> white { 255, 255, 255, 255 };
	_white_texture = _create_texture(1, 1, TextureFormat::RGBA8_UNORM, white.data());

	_gl->Enable(GL_DEPTH_TEST);
	_gl->Enable(GL_CULL_FACE);
	_gl->ClearColor(0.0f, 0.0f, 0.0f, 1.0f);

	// A context is current on one thread at a time, and the render thread draws.
	SDL_GL_MakeCurrent(_sdl_window, nullptr);
}

CompatibilityRenderer::~CompatibilityRenderer() {
	SDL_GL_MakeCurrent(_sdl_window, _context);
	for (const auto& [mesh, buffers] : _mesh_cache)
		_delete_mesh(buffers);
	for (const auto& [texture, name] : _texture_cache)
		_gl->DeleteTextures(1, &name);
	_gl->DeleteTextures(1, &_white_texture);
	_gl->DeleteBuffers(1, &_frame_buffer);
	_gl->DeleteBuffers(1, &_object_buffer);
	_gl->DeleteProgram(_program);
	SDL_GL_DestroyContext(_context);
}

void CompatibilityRenderer::_create_context() {
	if (_try_create_context("opengl", SDL_GL_CONTEXT_PROFILE_CORE, 3, 3))
		return;
	const std::string gl_error = SDL_GetError();
	_is_es = _try_create_context("opengles2", SDL_GL_CONTEXT_PROFILE_ES, 3, 0);
	fassert(_is_es, std::format("No OpenGL 3.3 ({}) or OpenGL ES 3.0 ({}) context", gl_error, SDL_GetError()));
}

// The engine's window isn't created for OpenGL. SDL's own renderers convert the window they are given, and it
// stays converted once they are gone.
bool CompatibilityRenderer::_try_create_context(const char* sdl_driver, int profile, int major, int minor) {
	SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
	SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);
	SDL_Renderer* converter = SDL_CreateRenderer(_sdl_window, sdl_driver);
	if (!converter)
		return false;
	SDL_DestroyRenderer(converter);

	SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, profile);
	SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, major);
	SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, minor);
	_context = SDL_GL_CreateContext(_sdl_window);
	return _context != nullptr;
}

uint32_t CompatibilityRenderer::_compile_stage(uint32_t stage, const char* source) {
	const uint32_t shader = _gl->CreateShader(stage);
	_gl->ShaderSource(shader, 1, &source, nullptr);
	_gl->CompileShader(shader);
	GLint compiled = GL_FALSE;
	_gl->GetShaderiv(shader, GL_COMPILE_STATUS, &compiled);
	if (!compiled) {
		std::array<char, 1024> log {};
		_gl->GetShaderInfoLog(shader, log.size(), nullptr, log.data());
		fassert(false, std::format("Compatibility shader failed to compile: {}", log.data()));
	}
	return shader;
}

void CompatibilityRenderer::_create_program() {
	const std::expected<GlslShader, std::string> shader =
			compile_slang_to_glsl(load_shader_source(), _is_es ? GlslDialect::GLSL_ES_300 : GlslDialect::GLSL_330);
	if (!shader)
		fassert(false, std::format("Compatibility shader failed to compile: {}", shader.error()));
	const uint32_t vertex = _compile_stage(GL_VERTEX_SHADER, shader->vertex.c_str());
	const uint32_t fragment = _compile_stage(GL_FRAGMENT_SHADER, shader->pixel.c_str());
	_program = _gl->CreateProgram();
	_gl->AttachShader(_program, vertex);
	_gl->AttachShader(_program, fragment);
	_gl->LinkProgram(_program);
	_gl->DeleteShader(vertex);
	_gl->DeleteShader(fragment);

	GLint linked = GL_FALSE;
	_gl->GetProgramiv(_program, GL_LINK_STATUS, &linked);
	if (!linked) {
		std::array<char, 1024> log {};
		_gl->GetProgramInfoLog(_program, log.size(), nullptr, log.data());
		fassert(false, std::format("Compatibility shader failed to link: {}", log.data()));
	}

	// These GLSL versions have no explicit bindings, so blocks and samplers are found by name.
	const auto bind_block = [this](const char* name, uint32_t binding) {
		const uint32_t index = _gl->GetUniformBlockIndex(_program, name);
		fassert(index != GL_INVALID_INDEX, std::format("Compatibility shader has no uniform block {}", name));
		_gl->UniformBlockBinding(_program, index, binding);
	};
	bind_block("FrameData_std140", FRAME_BINDING);
	bind_block("ObjectData_std140", OBJECT_BINDING);
	const GLint sampler = _gl->GetUniformLocation(_program, "baseColorTexture");
	fassert(sampler >= 0, "Compatibility shader has no baseColorTexture sampler");
	_gl->UseProgram(_program);
	_gl->Uniform1i(sampler, 0);
}

uint32_t CompatibilityRenderer::_create_texture(
		uint32_t width,
		uint32_t height,
		TextureFormat format,
		const uint8_t* pixels
) {
	const GlTextureFormat gl_format = to_gl_format(format);
	uint32_t texture = 0;
	_gl->GenTextures(1, &texture);
	_gl->BindTexture(GL_TEXTURE_2D, texture);
	_gl->TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, gl_format.filter);
	_gl->TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, gl_format.filter);
	// Texture rows are tightly packed.
	_gl->PixelStorei(GL_UNPACK_ALIGNMENT, 1);
	_gl->TexImage2D(
			GL_TEXTURE_2D,
			0,
			gl_format.internal_format,
			static_cast<GLsizei>(width),
			static_cast<GLsizei>(height),
			0,
			gl_format.format,
			gl_format.type,
			pixels
	);
	return texture;
}

uint32_t CompatibilityRenderer::_get_or_create_texture(const Ref<Texture>& texture) {
	if (!texture || !texture->is_loaded())
		return _white_texture;
	if (auto it = _texture_cache.find(texture); it != _texture_cache.end())
		return it->second;

	const uint32_t width = get_texture_dimension(*texture, "width"_ss);
	const uint32_t height = get_texture_dimension(*texture, "height"_ss);
	const auto& pixels = texture->get_pixel_data();
	const size_t expected_size = size_t { width } * height * Texture::get_bytes_per_pixel(texture->get_format());
	if (expected_size == 0 || pixels.size() < expected_size)
		return _white_texture;

	const uint32_t name = _create_texture(width, height, texture->get_format(), pixels.data());
	_texture_cache.emplace(texture, name);
	return name;
}

const CompatibilityRenderer::MeshBuffers& CompatibilityRenderer::_get_or_create_mesh(
		const std::shared_ptr<MeshData>& mesh
) {
	if (auto it = _mesh_cache.find(mesh); it != _mesh_cache.end())
		return it->second;

	const CowVector<Vertex>& vertices = mesh->get_vertices();
	const CowVector<Index>& indices = mesh->get_indices();
	MeshBuffers buffers { .index_count = static_cast<int32_t>(indices.size()) };

	_gl->GenVertexArrays(1, &buffers.vertex_array);
	_gl->BindVertexArray(buffers.vertex_array);

	const std::span<const Vertex> vertex_data(vertices);
	_gl->GenBuffers(1, &buffers.vertex_buffer);
	_gl->BindBuffer(GL_ARRAY_BUFFER, buffers.vertex_buffer);
	_gl->BufferData(
			GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(vertex_data.size_bytes()), vertex_data.data(), GL_STATIC_DRAW
	);

	const std::span<const Index> index_data(indices);
	_gl->GenBuffers(1, &buffers.index_buffer);
	_gl->BindBuffer(GL_ELEMENT_ARRAY_BUFFER, buffers.index_buffer);
	_gl->BufferData(
			GL_ELEMENT_ARRAY_BUFFER, static_cast<GLsizeiptr>(index_data.size_bytes()), index_data.data(), GL_STATIC_DRAW
	);

	const auto set_attribute = [this](uint32_t location, int32_t component_count, size_t offset) {
		_gl->EnableVertexAttribArray(location);
		_gl->VertexAttribPointer(
				location, component_count, GL_FLOAT, GL_FALSE, sizeof(Vertex), reinterpret_cast<const void*>(offset)
		);
	};
	set_attribute(0, 3, offsetof(Vertex, position));
	set_attribute(1, 3, offsetof(Vertex, normal));
	set_attribute(2, 2, offsetof(Vertex, uv));

	return _mesh_cache.emplace(mesh, buffers).first->second;
}

void CompatibilityRenderer::_delete_mesh(const MeshBuffers& mesh) {
	_gl->DeleteVertexArrays(1, &mesh.vertex_array);
	_gl->DeleteBuffers(1, &mesh.vertex_buffer);
	_gl->DeleteBuffers(1, &mesh.index_buffer);
}

// The caches own their keys, so an entry only the cache still refers to can never be drawn again.
void CompatibilityRenderer::_free_unused_resources() {
	std::erase_if(_mesh_cache, [this](const auto& entry) {
		if (entry.first.use_count() > 1)
			return false;
		_delete_mesh(entry.second);
		return true;
	});
	std::erase_if(_texture_cache, [this](const auto& entry) {
		if (entry.first->get_reference_count() > 1)
			return false;
		_gl->DeleteTextures(1, &entry.second);
		return true;
	});
}

void CompatibilityRenderer::_upload_frame(const RenderScene& scene) {
	const Transform& camera = scene.get_camera_transform();
	const Matrix view = camera.to_matrix_no_scale().inverse();

	FrameUniforms frame {};
	frame.view_proj = view * scene.get_camera_projection().get_matrix();
	frame.camera_position = camera.position;

	const auto& lights = scene.get_lights();
	if (lights.size() > MAX_LIGHTS && !_warned_light_count) {
		_warned_light_count = true;
		std::println(
				std::cerr, "warning: CompatibilityRenderer draws {} lights, the scene has {}", MAX_LIGHTS, lights.size()
		);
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

	_gl->BindBuffer(GL_UNIFORM_BUFFER, _frame_buffer);
	_gl->BufferData(GL_UNIFORM_BUFFER, sizeof(frame), &frame, GL_STREAM_DRAW);
}

void CompatibilityRenderer::_render_scene(const RenderScene capture) {
	// SDL returns early when the context is already current on this thread.
	SDL_GL_MakeCurrent(_sdl_window, _context);

	_gl->Viewport(0, 0, _window->properties.width, _window->properties.height);
	_gl->Clear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
	_upload_frame(capture);

	_gl->ActiveTexture(GL_TEXTURE0);
	for (const RenderScene::EntityRender& entity : capture.get_entities()) {
		if (!entity.triangle_mesh)
			continue;
		const MeshBuffers& mesh = _get_or_create_mesh(entity.triangle_mesh);

		if (!_warned_custom_shader && object_cast<const ShaderMaterial>(entity.material.get())) {
			_warned_custom_shader = true;
			std::println(std::cerr, "warning: CompatibilityRenderer draws ShaderMaterial as the standard material");
		}
		static PBRMaterial default_material;
		const PBRMaterial* material = object_cast<const PBRMaterial>(entity.material.get());
		if (!material)
			material = &default_material;

		const Matrix model = entity.transform.to_matrix_with_scale();
		const Color emissive = material->get_emissive_factor();
		const ObjectUniforms object {
			.model = model,
			.normal_matrix = model.inverse().transposed(),
			.base_color_factor = material->get_base_color_factor(),
			.emissive_factor = Vector3f(emissive.r, emissive.g, emissive.b),
			// As in VexRenderer, whose default metallic/roughness texture has no metalness.
			.metallic_factor = material->get_metallic_roughness_texture() ? material->get_metallic_factor() : 0.0f,
			.roughness_factor = material->get_roughness_factor(),
		};
		// Replacing the whole store lets the driver keep the copy earlier draws still read.
		_gl->BindBuffer(GL_UNIFORM_BUFFER, _object_buffer);
		_gl->BufferData(GL_UNIFORM_BUFFER, sizeof(object), &object, GL_STREAM_DRAW);

		_gl->BindTexture(GL_TEXTURE_2D, _get_or_create_texture(material->get_base_color_texture()));
		_gl->BindVertexArray(mesh.vertex_array);
		_gl->DrawElements(GL_TRIANGLES, mesh.index_count, GL_UNSIGNED_INT, nullptr);
	}

	_free_unused_resources();
	SDL_GL_SwapWindow(_sdl_window);
}

} //namespace feather
