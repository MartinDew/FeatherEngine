module;

module feather.resources;

import std.compat;

namespace feather {

static String import_path(const String& path) {
	return path + ".import";
}

std::expected<std::optional<RID>, String> ResourceLoader::_read_rid(const String& path) {
	const String import_file = import_path(path);
	auto text = FileSystem::get()->read_text(import_file);
	if (!text) {
		if (FileSystem::get()->exists(import_file))
			return std::unexpected(String::format("{}: can't be read", import_file));
		return std::nullopt;
	}

	auto entries = TomlSerializer::parse(*text, import_file);
	if (!entries)
		return std::unexpected(entries.error());

	for (const auto& [name, value] : *entries) {
		if (name != "resource/rid")
			continue;
		auto id = value.as<int64_t>();
		if (id && *id > 0)
			return RID { static_cast<size_t>(*id) };
	}
	return std::nullopt;
}

RID ResourceLoader::_get_file_rid(const String& engine_path) {
	// Symlinks are resolved in an engine path, so a link shares the import file of its target.
	auto& fs = *FileSystem::get();
	auto& registry = *ResourceRegistry::get();
	if (!fs.is_file(engine_path))
		return registry._get_path_rid(engine_path);

	// Keeps another thread from reading an import file that is half written.
	static std::mutex mutex;
	std::scoped_lock lock(mutex);

	const auto read = _read_rid(engine_path);
	if (!read) {
		// Left as it is: it may still hold the RID other files refer to, for example between merge conflict markers.
		std::println(std::cerr, "warning: using a temporary RID, fix or delete the import file: {}", read.error());
		return registry._get_path_rid(engine_path);
	}

	if (const std::optional<RID> saved = *read) {
		const String owner = registry.get_path(*saved);
		// A copied sidecar repeats a RID, so the first file to claim it keeps it for as long as that file exists.
		if (owner.empty() || owner == engine_path || !fs.is_file(owner)) {
			registry._set_path_rid(engine_path, *saved);
			return *saved;
		}
	}

	const RID rid = registry._get_path_rid(engine_path);
	_write_rid(engine_path, rid);
	return rid;
}

void ResourceLoader::_write_rid(const String& path, RID rid) {
	if (Engine::is_demo())
		return;

	auto& fs = *FileSystem::get();

	fassert(rid.is_valid(), "Resource must have a valid RID to write it to disk");
	fassert(!path.empty(), "Path must not be empty");

	// engine:// files and symlinks leading out of the project are never tagged.
	if (!fs.is_within_project(path))
		return;

	TomlBuilder builder;
	builder.add_entry("resource/rid", Variant { rid.id });
	fs.write_text(import_path(path), builder.build());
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

// A file this thread is loading, listed for as long as the scope lives.
class LoadingScope {
	struct Entry {
		String engine_path;
		Resource* resource;
	};
	static std::vector<Entry>& _get_entries() {
		thread_local std::vector<Entry> entries;
		return entries;
	}

public:
	LoadingScope(const String& engine_path, Resource& resource) {
		_get_entries().push_back({ engine_path, &resource });
	}
	~LoadingScope() { _get_entries().pop_back(); }
	LoadingScope(const LoadingScope&) = delete;
	LoadingScope& operator=(const LoadingScope&) = delete;

	static Ref<Resource> find(const String& engine_path) {
		auto it = std::ranges::find(_get_entries(), engine_path, &Entry::engine_path);
		return it == _get_entries().end() ? Ref<Resource>() : Ref<Resource>(it->resource);
	}
};

static void log_load_failure(const String& path, const String& reason) {
	std::println(std::cerr, "ResourceLoader: Failed to load '{}': {}", path, reason);
}

Ref<Resource> ResourceLoader::load(const String& path) {
	auto extension = path.get_extension();
	auto disk_path = FileSystem::get()->to_disk_path(path);
	const String engine_path = FileSystem::get()->to_engine_path(disk_path);
	auto& registry = *ResourceRegistry::get();

	if (Ref<Resource> loaded = registry._get_by_path(engine_path))
		return loaded;

	// Asked for again while it loads, by a listener or an asset that refers back to it.
	if (Ref<Resource> loading = LoadingScope::find(engine_path))
		return loading;

	if (extension.empty()) {
		std::cerr << "ResourceLoader: Cannot load resource without extension: " << path << std::endl;
		return nullptr;
	}

	// Copied, not referenced: loading an extension can register more loaders, which reallocates the list.
	for (const std::shared_ptr<ResourceFormatLoader> loader : _format_loaders) {
		if (loader->recognize_extension(extension)) {
			auto instantiated = loader->instantiate(disk_path);
			if (!instantiated) {
				log_load_failure(path, instantiated.error());
				return nullptr;
			}
			Ref<Resource> res = std::move(*instantiated);
			if (!res)
				return nullptr;
			registry._set_resource_rid(*res, _get_file_rid(engine_path));
			{
				LoadingScope scope(engine_path, *res);
				registry.on_preload.execute(res);
				if (auto filled = loader->load(res, disk_path); !filled) {
					log_load_failure(path, filled.error());
					return nullptr;
				}
			}
			// Registered only once loaded, so a concurrent load never finds a half-filled resource.
			Ref<Resource> registered = registry._register_loaded_resource(*res);
			if (registered != res)
				return registered;
			if (loader->requires_immediate_load())
				_pinned.push_back(res);
			registry.on_load.execute(res);
			return res;
		}
	}

	std::cerr << "ResourceLoader: No loader for extension '" << extension << "' for resource: " << path << std::endl;
	return nullptr;
}

Ref<Resource> ResourceLoader::load(RID rid) {
	auto& registry = *ResourceRegistry::get();
	// By path first: get_by_rid can return a resource that another thread is still loading.
	if (const String path = registry.get_path(rid); !path.empty())
		return load(path);

	// Resources made in code have no file to load.
	if (Ref<Resource> resource = registry.get_by_rid(rid))
		return resource;

	std::cerr << "ResourceLoader: No resource has RID " << rid.id << std::endl;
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
	const String project_root("res://");
	if (!fs.is_directory(project_root))
		return;

	size_t indexed = 0;
	size_t loaded = 0;

	for (const String& path : fs.list_directory(project_root, true)) {
		if (!fs.is_file(path))
			continue;

		const auto extension = path.get_extension();
		for (const auto& loader : _format_loaders) {
			if (!loader->recognize_extension(extension))
				continue;

			// Extensions load now, which also settles whether the library is one; the rest load when requested.
			if (loader->requires_immediate_load()) {
				if (!load(path))
					break;
				++loaded;
			}
			else if (
					const String engine_path = fs.to_engine_path(path);
					!ResourceRegistry::get()->_get_by_path(engine_path)
			)
			{
				_get_file_rid(engine_path);
			}
			++indexed;
			break;
		}
	}

	std::println(std::cout, "ResourceLoader: Indexed {} project resources, loaded {}.", indexed, loaded);
}

} // namespace feather
