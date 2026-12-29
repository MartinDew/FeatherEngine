module;

module feather.resources;

import std.compat;

namespace feather {

static constexpr std::string_view uid_entry = "resource/rid";

static Path import_path(Path path) {
	path += ".import";
	return path;
}

std::optional<ResourceUID> ResourceLoader::_read_uid(const Path& path) {
	auto text = FileSystem::get()->read_text(import_path(path));
	if (!text)
		return std::nullopt;

	auto entries = TomlSerializer::parse(*text, import_path(path).string());
	if (!entries) {
		std::println(std::cerr, "warning: ignoring import file: {}", entries.error());
		return std::nullopt;
	}

	for (const auto& [name, value] : *entries) {
		if (name != uid_entry)
			continue;
		auto id = value.as<int64_t>();
		if (id && *id > 0)
			return ResourceUID { static_cast<size_t>(*id) };
	}
	return std::nullopt;
}

void ResourceLoader::_write_uid(const Path& path, ResourceUID uid) {
	if (Engine::is_demo())
		return;

	auto& fs = *FileSystem::get();

	fassert(uid.is_valid(), "Resource must have a valid uid to write it to disk");
	fassert(!path.empty(), "Path must not be empty");

	// engine:// files and symlinks leading out of the project are never tagged.
	if (!fs.is_within_project(path))
		return;

	TomlBuilder builder;
	builder.add_entry(uid_entry, Variant { uid.id });
	fs.write_text(import_path(path), builder.build());
}

ResourceUID ResourceLoader::_get_file_uid(const Path& path, const String& key) {
	auto& fs = *FileSystem::get();
	auto& registry = *ResourceRegistry::get();
	if (!fs.is_file(path))
		return registry._get_path_uid(key);

	// Keeps another thread from reading an import file that is half written.
	static std::mutex mutex;
	std::scoped_lock lock(mutex);

	if (auto saved = _read_uid(path)) {
		const Path owner = registry.get_path(*saved);
		// A copied sidecar repeats a uid, so the first file to claim it keeps it for as long as that file exists.
		if (owner.empty() || owner == Path(key.view()) || !fs.is_file(owner)) {
			registry._set_path_uid(key, *saved);
			return *saved;
		}
	}

	const ResourceUID uid = registry._get_path_uid(key);
	_write_uid(path, uid);
	return uid;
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

static String strip_extension(const Path& path) {
	const std::string ext = path.extension().string();
	return String(std::string_view(ext).substr(ext.starts_with('.') ? 1 : 0));
}

Ref<Resource> ResourceLoader::load(const Path& path) {
	auto extension = strip_extension(path);
	auto disk_path = FileSystem::get()->to_disk_path(path);
	const String key = FileSystem::get()->to_engine_path(disk_path).string();
	auto& self = *get();
	auto& registry = *ResourceRegistry::get();

	if (Ref<Resource> cached = registry._get_by_path(key))
		return cached;

	if (extension.empty()) {
		std::cerr << "ResourceLoader: Cannot load resource without extension: " << path << std::endl;
		return nullptr;
	}

	for (const auto& loader : self._format_loaders) {
		if (loader->recognize_extension(extension)) {
			Ref<Resource> res = loader->instantiate(disk_path);
			if (!res)
				return nullptr;
			registry._set_resource_uid(*res, _get_file_uid(disk_path, key));
			registry.on_preload.execute(res);
			loader->load(res, disk_path);
			// Cached only once loaded, so a concurrent load never finds a half-filled resource.
			Ref<Resource> cached = registry._cache(*res);
			if (cached != res)
				return cached;
			if (loader->requires_immediate_load())
				self._pinned.push_back(res);
			registry.on_load.execute(res);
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
	size_t indexed = 0;
	size_t loaded = 0;

	for (const Path& path : fs.list_directory(project_root, true)) {
		if (!fs.is_file(path))
			continue;

		const auto extension = strip_extension(path);
		for (const auto& loader : self._format_loaders) {
			if (!loader->recognize_extension(extension))
				continue;

			// Extensions load now, which also settles whether the library is one; the rest load when requested.
			if (loader->requires_immediate_load()) {
				if (!load(path))
					break;
				++loaded;
			}
			else if (const String key = fs.to_engine_path(path).string(); !ResourceRegistry::get()->_get_by_path(key)) {
				_get_file_uid(path, key);
			}
			++indexed;
			break;
		}
	}

	std::println(std::cout, "ResourceLoader: Indexed {} project resources, loaded {}.", indexed, loaded);
}

} // namespace feather
