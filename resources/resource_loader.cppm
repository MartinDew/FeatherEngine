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

	std::atomic<size_t> m_counter { 1 };

	std::unordered_map<RID, Ref<Resource>> _cache;
	std::unordered_map<String, Ref<Resource>> _path_cache;
	std::vector<std::shared_ptr<ResourceFormatLoader>> _format_loaders;

	static std::optional<RID> _read_rid(const Path& path);
	static void _reserve_rid(RID rid);
	static void _assign_rid(const Path& path, const Ref<Resource>& res);
	static void _write_rid(Path path, const Ref<Resource>& res);

public:
	ResourceLoader();

	static RID generate_rid();

	// Allows manually registering a resource
	// Useful for resources that are static and don't need to be loaded
	static void register_resource(Ref<Resource> res);

	Ref<Resource> load(const Path& path);
	template <std::derived_from<Resource> T>
	Ref<T> load(const Path& path) {
		return load(path).template ref_cast<T>();
	}

	void add_resource_format_loader(std::shared_ptr<ResourceFormatLoader> loader);
	void remove_resource_format_loader(std::shared_ptr<ResourceFormatLoader> loader);

	void index_project();
};

} //namespace feather
