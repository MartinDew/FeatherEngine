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

	// Empty when no RID is saved beside the file, an error when its import file is there but can't be read.
	static std::expected<std::optional<RID>, String> _read_rid(const String& path);
	static void _write_rid(const String& path, RID rid);
	// The RID saved beside the file at `engine_path`, or one chosen for it and saved there.
	static RID _get_file_rid(const String& engine_path);

public:
	ResourceLoader();

	// The loaded resource for `path`, loading it first when nothing holds it. Null when it can't be loaded. Asked for
	// while the same thread is loading it, returns it as it is so far.
	Ref<Resource> load(const String& path);
	template <std::derived_from<Resource> T>
	Ref<T> load(const String& path) {
		return load(path).template ref_cast<T>();
	}

	// The resource with this RID, loading its file when nothing holds it. Null when the RID isn't known.
	Ref<Resource> load(RID rid);
	template <std::derived_from<Resource> T>
	Ref<T> load(RID rid) {
		return load(rid).template ref_cast<T>();
	}

	void add_resource_format_loader(std::shared_ptr<ResourceFormatLoader> loader);
	void remove_resource_format_loader(std::shared_ptr<ResourceFormatLoader> loader);

	// Gives every resource file in the project its RID, and loads the ones that must be there before anything else.
	// Hidden files and directories are skipped.
	void index_project();
};

} //namespace feather
