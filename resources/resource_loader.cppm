module;

#include <framework/reflection_macros.h>

#include <framework/singleton_helpers.h>
#ifndef FEATHER_REFLECTION_PARSER
#include "resource_loader.gen.h"
#endif

export module feather.resources:resource_loader;

import std.compat;
import feather.framework;
import :resource;
import :resource_format_loader;
import feather.reflection;

export namespace feather {

class FEATHER_RESOURCES_API ResourceLoader : public Reflected {
	FCLASS(singleton);

	// Loaded caches live in Resource and don't own what they hold. These keep alive the resources that must stay
	// loaded for the whole run (extensions), and are released with the loader.
	std::vector<Ref<Resource>> _pinned;
	std::vector<std::shared_ptr<ResourceFormatLoader>> _format_loaders;

public:
	ResourceLoader();

	// The loaded resource for `path`, loading it first when nothing holds it. Null when it can't be loaded.
	Ref<Resource> load(const Path& path);
	template <std::derived_from<Resource> T>
	Ref<T> load(const Path& path) {
		return load(path).template ref_cast<T>();
	}

	// The live resource with this id, or null once its last reference is gone.
	static Ref<Resource> get_by_uid(ResourceUID uid);

	void add_resource_format_loader(std::shared_ptr<ResourceFormatLoader> loader);
	void remove_resource_format_loader(std::shared_ptr<ResourceFormatLoader> loader);

	void index_project();
};

} //namespace feather
