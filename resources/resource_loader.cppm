module;

#include <framework/reflection_macros.h>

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

class FEATHER_RESOURCES_API ResourceLoader final : public Reflected, public Singleton<ResourceLoader> {
	FCLASS();

	// ResourceRegistry doesn't keep resources alive, so the ones that must stay loaded for the whole run (extensions)
	// are held here and released with the loader.
	std::vector<Ref<Resource>> _pinned;
	std::vector<std::shared_ptr<ResourceFormatLoader>> _format_loaders;

	static std::optional<ResourceUID> _read_uid(const Path& path);
	static void _write_uid(const Path& path, ResourceUID uid);
	// The uid saved beside the file, or one chosen for it and saved there.
	static ResourceUID _get_file_uid(const Path& path, const String& key);

public:
	ResourceLoader();

	// The loaded resource for `path`, loading it first when nothing holds it. Null when it can't be loaded.
	Ref<Resource> load(const Path& path);
	template <std::derived_from<Resource> T>
	Ref<T> load(const Path& path) {
		return load(path).template ref_cast<T>();
	}

	void add_resource_format_loader(std::shared_ptr<ResourceFormatLoader> loader);
	void remove_resource_format_loader(std::shared_ptr<ResourceFormatLoader> loader);

	// Gives every resource file in the project its uid, and loads the ones that must be there before anything else.
	void index_project();
};

} //namespace feather
