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
	// The resource with its path set but no data. Null when the file isn't a resource, which is not an error.
	virtual std::expected<Ref<Resource>, String> instantiate(const String& path) = 0;

	// Fills the resource made by instantiate(). ResourceLoader logs an error and drops the resource.
	virtual std::expected<void, String> load(const Ref<Resource>& resource, const String& path) = 0;

	// If true, index_project calls load() immediately after instantiate
	inline virtual bool requires_immediate_load() const { return false; }

	ResourceFormatLoader() = default;

public:
	[[method]]
	virtual bool recognize_extension(std::string_view extension) const = 0;
};

} // namespace feather
