module feather.resources;

import std;

namespace feather {

bool ExtensionFormatLoader::recognize_extension(std::string_view extension) const {
	return extension == "dll" || extension == "so" || extension == "dylib";
}

std::expected<Ref<Resource>, String> ExtensionFormatLoader::instantiate(const String& path) {
	SharedLibrary lib;
	if (!lib.load(path)) {
		return std::unexpected(String::format("Failed to load library: {}", SharedLibrary::get_last_error()));
	}

	using LoadExtensionFn = Extension* (*)();
	auto load_fn = lib.get_typed_symbol<LoadExtensionFn>("_load_extension");
	if (!load_fn) {
		// A library that isn't a Feather extension.
		return nullptr;
	}

	Ref<Extension> ext { load_fn() };
	if (!ext.is_valid()) {
		return std::unexpected(String("_load_extension returned no extension"));
	}

	ext->_library_handle = std::move(lib);
	ext->set_path(path);
	return ext;
}

std::expected<void, String> ExtensionFormatLoader::load(const Ref<Resource>& resource, const String& path) {
	auto ext = resource.ref_cast<Extension>();
	Callable entry_fn = ext->_library_handle->get_symbol(ext->get_entry_point());
	if (!entry_fn.is_valid())
		return std::unexpected(String::format("Entry point '{}' not found in the extension", ext->get_entry_point()));

	entry_fn.call();
	std::println(std::cout, "ExtensionFormatLoader: Loaded extension '{}' from {}", ext->get_name(), path);
	return {};
}

} // namespace feather
