module;

#include <framework/reflection_macros.h>

#ifndef FEATHER_REFLECTION_PARSER
#include "primitive_mesh.gen.h"
#endif

export module feather.resources:primitive_mesh;

import std.compat;
import feather.framework;
import feather.reflection;
import :mesh;

export namespace feather {

class FEATHER_RESOURCES_API PrimitiveMesh : public Mesh {
	FCLASS(abstract);

protected:
	explicit PrimitiveMesh(const std::shared_ptr<MeshData>& mesh_data);

	void _post_create() override;

public:
	~PrimitiveMesh() override;

	bool is_loaded() override { return true; };
};

class FEATHER_RESOURCES_API BoxMesh : public PrimitiveMesh {
	FCLASS(embeddable);

public:
	BoxMesh();
};

} // namespace feather
