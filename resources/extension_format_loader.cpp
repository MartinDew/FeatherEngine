module feather.resources;

import std;

namespace feather {

bool ExtensionFormatLoader::recognize_extension(std::string_view extension) const {
	return extension == "dll" || extension == "so" || extension == "dylib";
}

Ref<Resource> ExtensionFormatLoader::instantiate(const Path& path) {
	auto lib = std::make_shared<SharedLibrary>();
	if (!lib->load(path.string())) {
		std::cerr << "ExtensionFormatLoader: Failed to load library: " << path << ": "
				  << SharedLibrary::get_last_error() << std::endl;
		return nullptr;
	}

	using LoadExtensionFn = Extension* (*)();
	auto load_fn = lib->get_typed_symbol<LoadExtensionFn>("_load_extension");
	if (!load_fn) {
		// Not a feather extension — silently ignore
		return nullptr;
	}

	// The extension is `new`'d in the DLL's own CRT heap, so it must be
	// `delete`d there too -- static CRT linking gives each binary its own
	// private heap on Windows, and freeing across that boundary corrupts it.
	using DestroyExtensionFn = void (*)(Extension*);
	auto destroy_fn = lib->get_typed_symbol<DestroyExtensionFn>("_destroy_extension");
	if (!destroy_fn) {
		std::cerr << "ExtensionFormatLoader: extension exports _load_extension but not "
					 "_destroy_extension: "
				  << path << std::endl;
		return nullptr;
	}

	Extension* ext_raw = load_fn();
	if (!ext_raw) {
		return nullptr;
	}

	Ref<Extension> ext(ext_raw);
	ext->_library_handle = lib;
	ext->_destroy_fn = destroy_fn;
	ext->set_path(path);
	return ext;
}

void ExtensionFormatLoader::load(const Ref<Resource>& resource, const Path& path) {
	auto ext = resource.ref_cast<Extension>();
	Callable entry_fn = ext->_library_handle->get_symbol(ext->get_entry_point());
	if (entry_fn.is_valid()) {
		entry_fn.call();
		std::println(std::cout, "ExtensionFormatLoader: Loaded extension '{}' from {}", ext->get_name(), path.string());
	}
	else {
		std::cerr << "ExtensionFormatLoader: Entry point '" << ext->get_entry_point()
				  << "' not found in extension: " << path << std::endl;
	}
}

} // namespace feather
