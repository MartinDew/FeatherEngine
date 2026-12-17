module;

#include <framework/singleton_helpers.h>

module feather.resources;

import std.compat;

namespace feather {

FSINGLETON_INSTANCE(ResourceLoader)

ResourceLoader::ResourceLoader() {
	FSINGLETON_CONSTRUCT_INSTANCE();

	ClassDB::on_subclass_registered(ResourceFormatLoader::get_class_static(), [](std::string_view class_name) {
		auto loader = ClassDB::create_object<ResourceFormatLoader>(class_name);
		if (loader) {
			std::println(std::cout, "Registered resource format loader: {}", class_name);
			ResourceLoader::get()->add_resource_format_loader(std::shared_ptr<ResourceFormatLoader>(std::move(loader)));
		}
	});
};

Ref<Resource> ResourceLoader::get_by_uid(ResourceUID uid) {
	return Resource::find_by_uid(uid);
}

static String strip_extension(const Path& path) {
	const std::string ext = path.extension().string();
	return String(std::string_view(ext).substr(ext.starts_with('.') ? 1 : 0));
}

Ref<Resource> ResourceLoader::load(const Path& path) {
	auto extension = strip_extension(path);
	auto disk_path = FileSystem::get()->to_disk_path(path);
	const String key = FileSystem::get()->to_engine_path(disk_path).string();
	auto& self = *get();

	if (Ref<Resource> cached = Resource::_find_by_path(key)) {
		if (!cached->is_loaded()) {
			for (const auto& loader : self._format_loaders) {
				if (loader->recognize_extension(extension)) {
					loader->load(cached, disk_path);
					break;
				}
			}
		}
		return cached;
	}

	if (extension.empty()) {
		std::cerr << "ResourceLoader: Cannot load resource without extension: " << path << std::endl;
		return nullptr;
	}

	for (const auto& loader : self._format_loaders) {
		if (loader->recognize_extension(extension)) {
			Ref<Resource> res = loader->instantiate(disk_path);
			if (!res)
				return nullptr;
			loader->load(res, disk_path);
			// Published once loaded, so a concurrent load never finds a half-filled resource.
			if (Ref<Resource> existing = Resource::_claim_cache_key(*res, key))
				return existing;
			if (loader->requires_immediate_load())
				self._pinned.push_back(res);
			return res;
		}
	}

	std::cerr << "ResourceLoader: No loader for extension '" << extension << "' for resource: " << path << std::endl;
	return nullptr;
}

void ResourceLoader::add_resource_format_loader(std::shared_ptr<ResourceFormatLoader> loader) {
	_format_loaders.push_back(loader);
}

void ResourceLoader::remove_resource_format_loader(std::shared_ptr<ResourceFormatLoader> loader) {
	auto& loaders = _format_loaders;
	auto it = std::find(loaders.begin(), loaders.end(), loader);
	if (it != loaders.end()) {
		loaders.erase(it);
	}
}

void ResourceLoader::index_project() {
	auto& fs = *FileSystem::get();
	const Path project_root("res://");
	if (!fs.is_directory(project_root))
		return;

	auto& self = *get();
	size_t count = 0;

	for (const Path& path : fs.list_directory(project_root, true)) {
		if (!fs.is_file(path))
			continue;

		const auto extension = strip_extension(path);
		for (const auto& loader : self._format_loaders) {
			if (!loader->recognize_extension(extension))
				continue;

			// Only loaders that must run before anything else (extensions) have work to do at startup; the rest
			// load when first requested.
			if (loader->requires_immediate_load() && load(path))
				++count;
			break;
		}
	}

	std::println(std::cout, "ResourceLoader: Loaded {} startup resources.", count);
}

} // namespace feather
