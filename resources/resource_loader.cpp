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

RID ResourceLoader::generate_rid() {
	return RID { get()->m_counter.fetch_add(1, std::memory_order_relaxed) };
}

void ResourceLoader::register_resource(std::shared_ptr<Resource> res) {
	res->_rid = generate_rid();
	get()->_cache[res->_rid] = res;
}

static String strip_extension(const Path& path) {
	const std::string ext = path.extension().string();
	return String(std::string_view(ext).substr(ext.starts_with('.') ? 1 : 0));
}

std::shared_ptr<Resource> ResourceLoader::load(const Path& path) {
	auto extension = strip_extension(path);
	auto localized = FileSystem::get()->localize_path(path);
	const String key = FileSystem::get()->globalize_path(localized).string();

	auto it = get()->_path_cache.find(key);
	if (it != get()->_path_cache.end()) {
		auto res = it->second;
		if (!res->is_loaded()) {
			for (const auto& loader : get()->_format_loaders) {
				if (loader->recognize_extension(extension)) {
					loader->load(res, localized);
					break;
				}
			}
		}
		return res;
	}

	if (extension.empty()) {
		std::cerr << "ResourceLoader: Cannot load resource without extension: " << path << std::endl;
		return nullptr;
	}

	for (const auto& loader : get()->_format_loaders) {
		if (loader->recognize_extension(extension)) {
			auto res = loader->instantiate(localized);
			if (!res)
				return nullptr;
			res->_rid = generate_rid();
			get()->_cache[res->_rid] = res;
			get()->_path_cache[key] = res;
			loader->load(res, localized);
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

		const String key = fs.globalize_path(path).string();
		if (self._path_cache.contains(key))
			continue;

		auto extension = strip_extension(path);

		for (const auto& loader : self._format_loaders) {
			if (!loader->recognize_extension(extension))
				continue;

			auto res = loader->instantiate(path);
			if (!res)
				break; // loader explicitly declined (e.g. DLL without _load_extension)

			res->_rid = generate_rid();
			self._cache[res->_rid] = res;
			self._path_cache[key] = res;
			++count;

			if (loader->requires_immediate_load()) {
				loader->load(res, path);
			}
			break;
		}
	}

	std::println(std::cout, "ResourceLoader: Indexed {} project resources.", count);
}

} // namespace feather
