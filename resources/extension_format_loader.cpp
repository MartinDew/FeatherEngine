module feather.resources;

import std;

namespace feather {

bool ExtensionFormatLoader::recognize_extension(std::string_view extension) const {
	return extension == "dll" || extension == "so" || extension == "dylib";
}

Ref<Resource> ExtensionFormatLoader::instantiate(const String& path) {
	SharedLibrary lib;
	if (!lib.load(path)) {
		std::cerr << "ExtensionFormatLoader: Failed to load library: " << path << ": "
				  << SharedLibrary::get_last_error() << std::endl;
		return nullptr;
	}

	using LoadExtensionFn = Extension* (*)();
	auto load_fn = lib.get_typed_symbol<LoadExtensionFn>("_load_extension");
	if (!load_fn) {
		// Not a feather extension — silently ignore
		return nullptr;
	}

	Ref<Extension> ext { load_fn() };
	if (!ext.is_valid()) {
		std::println(std::cerr, "ExtensionFormatLoader: _load_extension returned no extension: {}", path);
		return nullptr;
	}

	ext->_library_handle = std::move(lib);
	ext->set_path(path);
	return ext;
}

bool ExtensionFormatLoader::load(const Ref<Resource>& resource, const String& path) {
	auto ext = resource.ref_cast<Extension>();
	Callable entry_fn = ext->_library_handle->get_symbol(ext->get_entry_point());
	if (!entry_fn.is_valid()) {
		std::cerr << "ExtensionFormatLoader: Entry point '" << ext->get_entry_point()
				  << "' not found in extension: " << path << std::endl;
		return false;
	}

	entry_fn.call();
	std::println(std::cout, "ExtensionFormatLoader: Loaded extension '{}' from {}", ext->get_name(), path);
	return true;
}

} // namespace feather
