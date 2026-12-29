module;

#include <slang-com-ptr.h>
#include <slang.h>

module feather.webgpu_renderer;

import std.compat;

namespace feather {

namespace {

std::string_view to_string_view(slang::IBlob* blob) {
	return blob ? std::string_view(static_cast<const char*>(blob->getBufferPointer()), blob->getBufferSize())
				: std::string_view("no details given");
}

std::expected<std::string, std::string> compile_entry_point(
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

	Slang::ComPtr<slang::IBlob> wgsl;
	if (SLANG_FAILED(linked->getEntryPointCode(0, 0, wgsl.writeRef(), diagnostics.writeRef())))
		return fail();
	return std::string(to_string_view(wgsl));
}

} //namespace

std::expected<WgslShader, std::string> compile_slang_to_wgsl(const WgslSource& source) {
	Slang::ComPtr<slang::IGlobalSession> slang;
	if (SLANG_FAILED(slang::createGlobalSession(slang.writeRef())))
		return std::unexpected("Slang could not be initialized");

	const slang::TargetDesc target { .format = SLANG_WGSL };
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

	std::expected<std::string, std::string> vertex =
			compile_entry_point(*session, *shader_module, source.vertex_entry, SLANG_STAGE_VERTEX);
	if (!vertex)
		return std::unexpected(std::move(vertex).error());
	std::expected<std::string, std::string> pixel =
			compile_entry_point(*session, *shader_module, source.pixel_entry, SLANG_STAGE_FRAGMENT);
	if (!pixel)
		return std::unexpected(std::move(pixel).error());
	return WgslShader { *std::move(vertex), *std::move(pixel) };
}

} //namespace feather
