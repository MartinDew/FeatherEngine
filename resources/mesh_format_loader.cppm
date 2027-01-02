module;

#include <assimp/Importer.hpp>

#include <framework/reflection_macros.h>
#ifndef FEATHER_REFLECTION_PARSER
#include "mesh_format_loader.gen.h"
#endif

export module feather.resources:mesh_format_loader;

import std;
import feather.framework;
import :resource_format_loader;
import feather.reflection;

export namespace feather {

// Todo : mesh format loader needs to be reworked because we don't necessarily load only mesh.
// It's possible to load a full scene. The problem is identifying the underlying meshes afterwards from the VFP.
class FEATHER_RESOURCES_API MeshFormatLoader : public ResourceFormatLoader {
	FCLASS();

	std::unique_ptr<Assimp::Importer> _importer;

protected:
	std::expected<Ref<Resource>, String> instantiate(const String& path) override;
	std::expected<void, String> load(const Ref<Resource>& resource, const String& path) override;

public:
	MeshFormatLoader();
	~MeshFormatLoader() override;

	[[method]]
	bool recognize_extension(std::string_view extension) const override;
};

} //namespace feather
