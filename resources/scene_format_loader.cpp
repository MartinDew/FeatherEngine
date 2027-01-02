module feather.resources;

import std;

namespace feather {

bool SceneFormatLoader::recognize_extension(std::string_view extension) const {
	return extension == "fscene";
}

Ref<Resource> SceneFormatLoader::instantiate(const String& path) {
	auto scene = make_ref<SceneResource>();
	scene->set_path(path);
	return scene;
}

void SceneFormatLoader::load(const Ref<Resource>& resource, const String& path) {
	const auto text = FileSystem::get()->read_text(path);
	if (!text) {
		std::println(std::cerr, "error: can't read scene '{}'", path);
		return;
	}
	auto root = JsonSerializer::parse_scene(*text, path);
	if (!root) {
		std::println(std::cerr, "error: can't load scene: {}", root.error());
		return;
	}
	resource.ref_cast<SceneResource>()->set_root(std::move(*root));
}

} // namespace feather
