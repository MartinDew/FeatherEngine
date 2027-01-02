module feather.resources;

import std;

namespace feather {

bool MaterialFormatLoader::recognize_extension(std::string_view extension) const {
	return extension == "mat";
}

std::expected<Ref<Resource>, String> MaterialFormatLoader::instantiate(const String& path) {
	auto material = make_ref<PBRMaterial>();
	material->set_path(path);
	return material;
}

std::expected<void, String> MaterialFormatLoader::load(const Ref<Resource>& resource, const String& path) {
	if (!FileSystem::get()->is_file(path))
		return std::unexpected(String("The file does not exist"));

	// Basic implementation since we lack a JSON/parsing library right now
	// Ideally, this parses the file at `path` and configures the material
	return {};
}

} // namespace feather
