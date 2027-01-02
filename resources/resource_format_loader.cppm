module;

#include <framework/reflection_macros.h>

#ifndef FEATHER_REFLECTION_PARSER
#include "resource_format_loader.gen.h"
#endif

export module feather.resources:resource_format_loader;

import std;
import feather.framework;
import :resource;
import feather.reflection;

export namespace feather {

class ResourceLoader;

class FEATHER_RESOURCES_API ResourceFormatLoader : public Reflected {
	FCLASS();
	friend ResourceLoader;

protected:
	// The resource with its path set but no data. Null when it can't be created; log the reason if that is an error.
	virtual Ref<Resource> instantiate(const String& path) = 0;

	// Fills the resource made by instantiate(). On false, which the format loader logs the reason for, ResourceLoader
	// drops the resource.
	virtual bool load(const Ref<Resource>& resource, const String& path) = 0;

	// If true, index_project calls load() immediately after instantiate
	inline virtual bool requires_immediate_load() const { return false; }

	ResourceFormatLoader() = default;

public:
	[[method]]
	virtual bool recognize_extension(std::string_view extension) const = 0;
};

} // namespace feather
