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

	RID _rid;

	[[name(path), get(public, ref), set(public, ref)]]
	String _cached_path;

	[[get(public), set(protected)]]
	bool _should_be_loaded;

protected:
	Resource();
	Resource(const Resource&) = delete;
	Resource& operator=(const Resource&) = delete;

	void _before_destroy() override;

public:
	~Resource() override;

	inline const String& get_path() const { return _cached_path; }
	inline void set_path(const String& path) { _cached_path = path; }

	// Resources may give specific ids
	[[method]]
	inline RID get_rid() {
		return _rid;
	};

	virtual SID get_sid() const { return SID::invalid(); };

	inline virtual bool is_loaded() { return false; };
};

} // namespace feather
