export module feather.resources:resource_registry;

import std.compat;
import feather.framework;
import feather.reflection;
import :resource;

export namespace feather {

// Knows every live resource by uid without keeping any alive, and which uid belongs to which file, loaded or not.
// Every delegate runs outside the registry's lock, on the thread that caused the event.
class FEATHER_RESOURCES_API ResourceRegistry {
	friend class Resource;
	friend class ResourceLoader;

	struct Entry {
		Resource* resource = nullptr;
		// Set once its file is loaded, which is when a load of its path can return it.
		bool is_cached = false;
	};

	std::mutex _mutex;
	std::mt19937_64 _random;
	std::unordered_map<ResourceUID, Entry> _resources;
	// Both directions of file ownership, kept for the whole run so a file loaded again gets the same uid.
	std::unordered_map<String, ResourceUID> _uid_by_path;
	std::unordered_map<ResourceUID, String> _path_by_uid;

	ResourceRegistry();

	ResourceUID _add(Resource& resource);
	void _remove(Resource& resource);
	// Random and unused. Fits a positive int64_t, the only integer TOML can store.
	ResourceUID _generate_uid();
	void _set_path_uid_locked(const String& key, ResourceUID uid);

	// The uid of the file `key`, choosing one when it has none.
	ResourceUID _get_path_uid(const String& key);
	// Gives `uid` to the file `key`, taking it from any other file.
	void _set_path_uid(const String& key, ResourceUID uid);
	void _set_resource_uid(Resource& resource, ResourceUID uid);
	Ref<Resource> _get_by_path(const String& key);
	// Caches `resource` for its uid's file unless another one already is, and returns whichever is cached.
	Ref<Resource> _cache(Resource& resource);

public:
	// ResourceLoader is about to fill the resource: it has its path and uid but no data.
	ThreadSafeDelegate<Ref<Resource>> on_preload;
	// ResourceLoader ran the format loader on the resource and cached it. A format loader can't report failure, so
	// the data may still be missing.
	ThreadSafeDelegate<Ref<Resource>> on_load;
	// No resource has this uid any more: the last one was freed, whether it was loaded or made in code.
	ThreadSafeDelegate<ResourceUID> on_unload;

	ResourceRegistry(const ResourceRegistry&) = delete;
	ResourceRegistry& operator=(const ResourceRegistry&) = delete;

	static ResourceRegistry* get();

	// Null once the resource's last reference is gone.
	Ref<Resource> get_by_uid(ResourceUID uid);
	// The file this uid belongs to, even when it isn't loaded. Empty for resources made in code.
	Path get_path(ResourceUID uid);
};

} // namespace feather
