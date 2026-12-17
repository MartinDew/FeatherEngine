module;

#include <framework/reflection_macros.h>

#ifndef FEATHER_REFLECTION_PARSER
#include "resource.gen.h"
#endif

export module feather.resources:resource;

import std.compat;
import feather.framework;
import feather.reflection;

export namespace feather {

class FEATHER_RESOURCES_API Resource : public RefCounted {
	FCLASS();
	friend class ResourceLoader;

	ResourceUID _uid;
	// Key under which ResourceLoader caches this resource by path; empty when it isn't cached.
	String _cache_key;

	[[name(path), get(public, ref), set(public, ref)]]
	Path _cached_path;

	[[get(public), set(protected)]]
	bool _should_be_loaded;

	static Ref<Resource> _find_by_path(const String& key);
	// Caches `resource` under `key`; the live resource already cached there wins and is returned instead.
	static Ref<Resource> _claim_cache_key(Resource& resource, const String& key);

protected:
	Resource();
	Resource(const Resource&) = delete;
	Resource& operator=(const Resource&) = delete;

public:
	~Resource() override;

	inline const Path& get_path() const { return _cached_path; }
	inline void set_path(const Path& path) { _cached_path = path; }

	// The live resource with this id; null once it has been freed. Doesn't keep anything alive on its own.
	static Ref<Resource> find_by_uid(ResourceUID uid);

	using FreedDelegate = ThreadSafeDelegate<ResourceUID>;
	using FreedCallback = FreedDelegate::DelegateFuncType;
	using FreedListenerId = FreedDelegate::id_t;

	// Called with the id of every resource as it is freed, from whichever thread dropped the last reference; the
	// resource is already gone, so a callback only has the id. Callbacks of one listener run one at a time.
	static FreedListenerId on_freed(const FreedCallback& callback);
	// Once this returns the callback is not running and never runs again, unless called from inside that callback.
	static void unregister_on_freed(FreedListenerId id);

	// Resources may give specific ids
	inline virtual ResourceUID get_uid() { return _uid; };

	inline virtual bool is_loaded() { return false; };
};

} // namespace feather
