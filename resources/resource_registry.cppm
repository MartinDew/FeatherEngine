export module feather.resources:resource_registry;

import std.compat;
import feather.framework;
import feather.reflection;
import :resource;

export namespace feather {

// Knows every live resource by uid, and the loaded ones by path, without keeping any of them alive. Every delegate
// runs outside the registry's lock, on the thread that caused the event.
class FEATHER_RESOURCES_API ResourceRegistry {
	friend class Resource;
	friend class ResourceLoader;

	struct Entry {
		Resource* resource = nullptr;
		// Empty when the resource isn't cached by path.
		String path_key;
	};

	std::mutex _mutex;
	std::mt19937_64 _random;
	std::unordered_map<ResourceUID, Entry> _resources;
	std::unordered_map<String, Resource*> _by_path;

	ResourceRegistry();

	ResourceUID _add(Resource& resource);
	void _remove(ResourceUID uid);
	Ref<Resource> _get_by_path(const String& key);
	// Caches `resource` under `key` unless another one already is, and returns whichever is cached.
	Ref<Resource> _claim_path(Resource& resource, const String& key);

public:
	// ResourceLoader is about to fill the resource: it has its path and uid but no data.
	ThreadSafeDelegate<Ref<Resource>> on_preload;
	// ResourceLoader ran the format loader on the resource and cached it. A format loader can't report failure, so
	// the data may still be missing.
	ThreadSafeDelegate<Ref<Resource>> on_load;
	// A resource was freed, whether it was loaded or made in code. Only its uid is left.
	ThreadSafeDelegate<ResourceUID> on_unload;

	ResourceRegistry(const ResourceRegistry&) = delete;
	ResourceRegistry& operator=(const ResourceRegistry&) = delete;

	static ResourceRegistry* get();

	// Null once the resource's last reference is gone.
	Ref<Resource> get_by_uid(ResourceUID uid);
};

} // namespace feather
