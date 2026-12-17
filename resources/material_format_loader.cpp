module feather.resources;

import std;

namespace feather {

bool MaterialFormatLoader::recognize_extension(std::string_view extension) const {
	return extension == "mat";
}

Ref<Resource> MaterialFormatLoader::instantiate(const Path& path) {
	auto material = make_ref<PBRMaterial>();
	material->set_path(path.string());
	return material;
}

void MaterialFormatLoader::load(const Ref<Resource>& resource, const Path& path) {
	// Basic implementation since we lack a JSON/parsing library right now
	// Ideally, this parses the file at `path` and configures the material
}

} // namespace feather
