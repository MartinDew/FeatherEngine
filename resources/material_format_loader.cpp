module feather.resources;

import std;

namespace feather {

bool MaterialFormatLoader::recognize_extension(std::string_view extension) const {
	return extension == "mat";
}

Ref<Resource> MaterialFormatLoader::instantiate(const String& path) {
	auto material = make_ref<PBRMaterial>();
	material->set_path(path);
	return material;
}

bool MaterialFormatLoader::load(const Ref<Resource>& resource, const String& path) {
	if (!FileSystem::get()->is_file(path)) {
		std::println(std::cerr, "MaterialFormatLoader: The file does not exist: {}", path);
		return false;
	}

	// Basic implementation since we lack a JSON/parsing library right now
	// Ideally, this parses the file at `path` and configures the material
	return true;
}

} // namespace feather
