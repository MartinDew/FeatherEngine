module;

#include <slang-com-ptr.h>
#include <slang.h>
#include <spirv_cross/spirv_cross_c.h>

module feather.compatibility_renderer;

import std.compat;

namespace feather {

namespace {

using SpirvOrError = std::expected<Slang::ComPtr<slang::IBlob>, std::string>;

std::string_view to_string_view(slang::IBlob* blob) {
	return blob ? std::string_view(static_cast<const char*>(blob->getBufferPointer()), blob->getBufferSize())
				: std::string_view("no details given");
}

SpirvOrError compile_to_spirv(
		slang::ISession& session,
		slang::IModule& shader_module,
		const std::string& entry,
		SlangStage stage
) {
	Slang::ComPtr<slang::IBlob> diagnostics;
	const auto fail = [&] { return std::unexpected(std::format("{}: {}", entry, to_string_view(diagnostics))); };

	Slang::ComPtr<slang::IEntryPoint> entry_point;
	if (SLANG_FAILED(shader_module.findAndCheckEntryPoint(
				entry.c_str(), stage, entry_point.writeRef(), diagnostics.writeRef()
		)))
		return fail();

	const std::array<slang::IComponentType*, 2> components { &shader_module, entry_point.get() };
	Slang::ComPtr<slang::IComponentType> program;
	if (SLANG_FAILED(session.createCompositeComponentType(
				components.data(), components.size(), program.writeRef(), diagnostics.writeRef()
		)))
		return fail();

	Slang::ComPtr<slang::IComponentType> linked;
	if (SLANG_FAILED(program->link(linked.writeRef(), diagnostics.writeRef())))
		return fail();

	Slang::ComPtr<slang::IBlob> spirv;
	if (SLANG_FAILED(linked->getEntryPointCode(0, 0, spirv.writeRef(), diagnostics.writeRef())))
		return fail();
	return spirv;
}

// The SPIRV-Cross calls after one that fails are skipped, and everything created belongs to the context.
std::expected<std::string, std::string> convert_to_glsl(slang::IBlob& spirv, SlangStage stage, GlslDialect dialect) {
	spvc_context context = nullptr;
	if (spvc_context_create(&context) != SPVC_SUCCESS)
		return std::unexpected("SPIRV-Cross could not be initialized");
	const std::unique_ptr<spvc_context_s, decltype(&spvc_context_destroy)> owner(context, &spvc_context_destroy);

	const bool is_vertex = stage == SLANG_STAGE_VERTEX;
	const bool is_es = dialect == GlslDialect::GLSL_ES_300;
	const auto name_varyings = [&](spvc_compiler compiler) {
		// These GLSL versions match varyings by name, which differ between stages in the SPIR-V.
		spvc_resources resources = nullptr;
		const spvc_reflected_resource* varyings = nullptr;
		size_t count = 0;
		const spvc_resource_type type = is_vertex ? SPVC_RESOURCE_TYPE_STAGE_OUTPUT : SPVC_RESOURCE_TYPE_STAGE_INPUT;
		if (spvc_compiler_create_shader_resources(compiler, &resources) != SPVC_SUCCESS ||
			spvc_resources_get_resource_list_for_type(resources, type, &varyings, &count) != SPVC_SUCCESS)
			return false;
		for (const spvc_reflected_resource& varying : std::span(varyings, count)) {
			const uint32_t location = spvc_compiler_get_decoration(compiler, varying.id, SpvDecorationLocation);
			spvc_compiler_set_name(compiler, varying.id, std::format("varying_{}", location).c_str());
		}
		return true;
	};

	spvc_parsed_ir ir = nullptr;
	spvc_compiler compiler = nullptr;
	spvc_compiler_options options = nullptr;
	const char* glsl = nullptr;
	const auto* words = static_cast<const SpvId*>(spirv.getBufferPointer());
	const size_t word_count = spirv.getBufferSize() / sizeof(SpvId);
	const auto set_bool = [&](spvc_compiler_option option, bool value) {
		return spvc_compiler_options_set_bool(options, option, value ? SPVC_TRUE : SPVC_FALSE) == SPVC_SUCCESS;
	};
	const bool converted = spvc_context_parse_spirv(context, words, word_count, &ir) == SPVC_SUCCESS &&
			spvc_context_create_compiler(context, SPVC_BACKEND_GLSL, ir, SPVC_CAPTURE_MODE_TAKE_OWNERSHIP, &compiler) ==
					SPVC_SUCCESS &&
			spvc_compiler_create_compiler_options(compiler, &options) == SPVC_SUCCESS &&
			spvc_compiler_options_set_uint(options, SPVC_COMPILER_OPTION_GLSL_VERSION, is_es ? 300 : 330) ==
					SPVC_SUCCESS &&
			set_bool(SPVC_COMPILER_OPTION_GLSL_ES, is_es) &&
			set_bool(SPVC_COMPILER_OPTION_GLSL_ENABLE_420PACK_EXTENSION, false) &&
			// Feather's depth range is [0, 1], OpenGL's is [-1, 1].
			set_bool(SPVC_COMPILER_OPTION_FIXUP_DEPTH_CONVENTION, is_vertex) &&
			spvc_compiler_install_compiler_options(compiler, options) == SPVC_SUCCESS && name_varyings(compiler) &&
			spvc_compiler_compile(compiler, &glsl) == SPVC_SUCCESS;
	if (!converted)
		return std::unexpected(std::format("SPIRV-Cross: {}", spvc_context_get_last_error_string(context)));
	return glsl;
}

} //namespace

std::expected<GlslShader, std::string> compile_slang_to_glsl(const SlangSource& source, GlslDialect dialect) {
	Slang::ComPtr<slang::IGlobalSession> slang;
	if (SLANG_FAILED(slang::createGlobalSession(slang.writeRef())))
		return std::unexpected("Slang could not be initialized");

	const slang::TargetDesc target { .format = SLANG_SPIRV, .profile = slang->findProfile("spirv_1_3") };
	const char* include_directory = source.include_directory.c_str();
	const slang::SessionDesc session_desc {
		.targets = &target,
		.targetCount = 1,
		// Keeps mul(matrix, vector) in shaders equal to Feather's vector * matrix.
		.defaultMatrixLayoutMode = SLANG_MATRIX_LAYOUT_COLUMN_MAJOR,
		.searchPaths = &include_directory,
		.searchPathCount = source.include_directory.empty() ? 0 : 1,
	};
	Slang::ComPtr<slang::ISession> session;
	if (SLANG_FAILED(slang->createSession(session_desc, session.writeRef())))
		return std::unexpected("Slang could not create a session");

	Slang::ComPtr<slang::IBlob> diagnostics;
	// The session owns the module.
	slang::IModule* shader_module = session->loadModuleFromSourceString(
			source.name.c_str(), source.name.c_str(), source.code.c_str(), diagnostics.writeRef()
	);
	if (!shader_module)
		return std::unexpected(std::string(to_string_view(diagnostics)));

	const auto compile = [&](const std::string& entry, SlangStage stage) {
		return compile_to_spirv(*session, *shader_module, entry, stage).and_then([&](const auto& spirv) {
			return convert_to_glsl(*spirv, stage, dialect);
		});
	};
	std::expected<std::string, std::string> vertex = compile(source.vertex_entry, SLANG_STAGE_VERTEX);
	if (!vertex)
		return std::unexpected(std::move(vertex).error());
	std::expected<std::string, std::string> pixel = compile(source.pixel_entry, SLANG_STAGE_FRAGMENT);
	if (!pixel)
		return std::unexpected(std::move(pixel).error());
	return GlslShader { *std::move(vertex), *std::move(pixel) };
}

} //namespace feather
