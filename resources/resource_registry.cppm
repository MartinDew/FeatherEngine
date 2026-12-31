export module feather.resources:resource_registry;

import std.compat;
import feather.framework;
import feather.reflection;
import :resource;

export namespace feather {

// Knows every live resource by RID without keeping any alive, and which RID belongs to which file, loaded or not.
// Every delegate runs outside the registry's lock, on the thread that caused the event.
class FEATHER_RESOURCES_API ResourceRegistry {
	friend class Resource;
	friend class ResourceLoader;

	struct Entry {
		Resource* resource = nullptr;
		// Set once its file is loaded: later loads of that file return this resource.
		bool is_reusable = false;
	};

	std::mutex _mutex;
	std::mt19937_64 _random;
	std::unordered_map<RID, Entry> _resources;
	// Both directions of file ownership, kept for the whole run so a file loaded again gets the same RID.
	std::unordered_map<String, RID> _rid_by_path;
	std::unordered_map<RID, String> _path_by_rid;

	using Lock = std::scoped_lock<std::mutex>;

	ResourceRegistry();

	RID _add(Resource& resource);
	void _remove(Resource& resource);

	// These take the caller's lock on _mutex, which has to cover the caller's own reads and writes too.
	// A generated RID is random and unused. It fits a positive int64_t, the only integer TOML can store.
	RID _generate_rid(const Lock&);
	void _link_path_to_rid(const Lock&, const String& key, RID rid);

	// The RID of the file `key`, choosing one when it has none.
	RID _get_path_rid(const String& key);
	// Gives `rid` to the file `key`, taking it from any other file.
	void _set_path_rid(const String& key, RID rid);
	void _set_resource_rid(Resource& resource, RID rid);
	Ref<Resource> _get_by_path(const String& key);
	// Makes later loads of the resource's file return it, unless another thread loaded the file first.
	// Returns the resource those loads get.
	Ref<Resource> _register_loaded_resource(Resource& resource);

public:
	// ResourceLoader is about to fill the resource: it has its path and RID but no data.
	ThreadSafeDelegate<Ref<Resource>> on_preload;
	// ResourceLoader ran the format loader on the resource, and later loads of its file return it. A format loader
	// can't report failure, so the data may still be missing.
	ThreadSafeDelegate<Ref<Resource>> on_load;
	// No resource has this RID any more: the last one was freed, whether it was loaded or made in code.
	ThreadSafeDelegate<RID> on_unload;

	ResourceRegistry(const ResourceRegistry&) = delete;
	ResourceRegistry& operator=(const ResourceRegistry&) = delete;

	static ResourceRegistry* get();

	// Null once the resource's last reference is gone.
	Ref<Resource> get_by_rid(RID rid);
	// The file this RID belongs to, even when it isn't loaded. Empty for resources made in code.
	Path get_path(RID rid);
};

} // namespace feather
