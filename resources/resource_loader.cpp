module;

module feather.resources;

import std.compat;

namespace feather {

void ResourceLoader::_write_rid(Path path, const Ref<Resource>& res) {
#if BETA
	if (Engine::get()->demo_setting.get()) {
		return;
	}
#endif
	auto& fs = *FileSystem::get();

	fassert(res->_rid.is_valid(), "Resource must have a valid RID to write it to disk");
	fassert(!path.empty(), "Path must not be empty");

	// engine:// files and symlinks leading out of the project are never tagged.
	if (!fs.is_within_project(path))
		return;

	TomlSerializer serializer;
	TomlBuilder builder;
	builder.add_entry("resource/rid", Variant { res->_rid.id });
	String content = builder.build();
	fs.write_text(path.replace_extension(".import"), content);
}

ResourceLoader::ResourceLoader() {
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

void ResourceLoader::register_resource(Ref<Resource> res) {
	res->_rid = generate_rid();
	get()->_cache[res->_rid] = res;

	// In-memory resources have no file to tag.
	const Path& path = res->get_path();
	if (!path.empty())
		_write_rid(path, res);
}

static String strip_extension(const Path& path) {
	const std::string ext = path.extension().string();
	return String(std::string_view(ext).substr(ext.starts_with('.') ? 1 : 0));
}

Ref<Resource> ResourceLoader::load(const Path& path) {
	auto extension = strip_extension(path);
	auto disk_path = FileSystem::get()->to_disk_path(path);
	const String key = FileSystem::get()->to_engine_path(disk_path).string();

	auto it = get()->_path_cache.find(key);
	if (it != get()->_path_cache.end()) {
		auto res = it->second;
		if (!res->is_loaded()) {
			for (const auto& loader : get()->_format_loaders) {
				if (loader->recognize_extension(extension)) {
					loader->load(res, disk_path);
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
			auto res = loader->instantiate(disk_path);
			if (!res)
				return nullptr;
			res->_rid = generate_rid();
			get()->_cache[res->_rid] = res;
			get()->_path_cache[key] = res;
			// load() also takes missing files, which get no .uid.
			if (FileSystem::get()->is_file(disk_path))
				_write_rid(disk_path, res);
			loader->load(res, disk_path);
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

	size_t count = 0;

	for (const Path& path : fs.list_directory(project_root, true)) {
		if (!fs.is_file(path))
			continue;

		const String key = fs.to_engine_path(path).string();
		if (_path_cache.contains(key))
			continue;

		auto extension = strip_extension(path);

		for (const auto& loader : _format_loaders) {
			if (!loader->recognize_extension(extension))
				continue;

			auto res = loader->instantiate(path);
			if (!res)
				break; // loader explicitly declined (e.g. DLL without _load_extension)

			res->_rid = generate_rid();
			_cache[res->_rid] = res;
			_path_cache[key] = res;
			++count;
			_write_rid(path, res);

			if (loader->requires_immediate_load()) {
				loader->load(res, path);
			}
			break;
		}
	}

	std::println(std::cout, "ResourceLoader: Indexed {} project resources.", count);
}

} // namespace feather
