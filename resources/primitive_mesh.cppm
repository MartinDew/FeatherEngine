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

public:
	PrimitiveMesh();
	~PrimitiveMesh() override;
};

class FEATHER_RESOURCES_API BoxMesh : public Mesh {
	FCLASS();

public:
	BoxMesh();
};

} // namespace feather
