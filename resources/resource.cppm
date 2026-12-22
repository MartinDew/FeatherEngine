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

class ResourceRegistry;

class FEATHER_RESOURCES_API Resource : public RefCounted {
	FCLASS();
	friend class ResourceRegistry;

	ResourceUID _uid;

	[[name(path), get(public, ref), set(public, ref)]]
	Path _cached_path;

	[[get(public), set(protected)]]
	bool _should_be_loaded;

protected:
	Resource();
	Resource(const Resource&) = delete;
	Resource& operator=(const Resource&) = delete;

public:
	~Resource() override;

	inline const Path& get_path() const { return _cached_path; }
	inline void set_path(const Path& path) { _cached_path = path; }

	// Resources may give specific ids
	inline virtual ResourceUID get_uid() { return _uid; };

	inline virtual bool is_loaded() { return false; };
};

} // namespace feather
