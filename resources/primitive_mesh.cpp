module;

#include <framework/reflection_macros.h>

module feather.resources;

import std.compat;

namespace feather {

namespace {

//// Primitive Mesh ////
static std::map<StaticString, RID> _primitive_mesh_registry;

//// Box Mesh ////

static constexpr float DX = 1;
static constexpr float DY = 1;
static constexpr float DZ = 1;

static constexpr Vector3 Point[8] = { Vector3(-DX / 2, DY / 2, -DZ / 2), Vector3(DX / 2, DY / 2, -DZ / 2),
									  Vector3(DX / 2, -DY / 2, -DZ / 2), Vector3(-DX / 2, -DY / 2, -DZ / 2),
									  Vector3(-DX / 2, DY / 2, DZ / 2),	 Vector3(-DX / 2, -DY / 2, DZ / 2),
									  Vector3(DX / 2, -DY / 2, DZ / 2),	 Vector3(DX / 2, DY / 2, DZ / 2) };

// Normals
static constexpr Vector3 N0(0.0f, 0.0f, -1.0f); // front
static constexpr Vector3 N1(0.0f, 0.0f, 1.0f); // back
static constexpr Vector3 N2(0.0f, -1.0f, 0.0f); // down
static constexpr Vector3 N3(0.0f, 1.0f, 0.0f); // up
static constexpr Vector3 N4(-1.0f, 0.0f, 0.0f); // left
static constexpr Vector3 N5(1.0f, 0.0f, 0.0f); // right

// clang-format off

static constexpr std::array<Vertex, 24> cube_vertices {
	Vertex { Point[0], N0, Vector2(0.0f, 1.0f)},
	Vertex { Point[1], N0, Vector2(1.0f, 1.0f)},
	Vertex { Point[2], N0, Vector2(1.0f, 0.0f)},
	Vertex { Point[3], N0, Vector2(0.0f, 0.0f)},
	Vertex { Point[4], N1, Vector2(1.0f, 1.0f)},
	Vertex { Point[5], N1, Vector2(1.0f, 0.0f)},
	Vertex { Point[6], N1, Vector2(0.0f, 0.0f)},
	Vertex { Point[7], N1, Vector2(0.0f, 1.0f)},
	Vertex { Point[3], N2, Vector2(0.0f, 1.0f)},
	Vertex { Point[2], N2, Vector2(1.0f, 1.0f)},
	Vertex { Point[6], N2, Vector2(1.0f, 0.0f)},
	Vertex { Point[5], N2, Vector2(0.0f, 0.0f)},
	Vertex { Point[0], N3, Vector2(0.0f, 0.0f)},
	Vertex { Point[4], N3, Vector2(0.0f, 1.0f)},
	Vertex { Point[7], N3, Vector2(1.0f, 1.0f)},
	Vertex { Point[1], N3, Vector2(1.0f, 0.0f)},
	Vertex { Point[0], N4, Vector2(1.0f, 1.0f)},
	Vertex { Point[3], N4, Vector2(1.0f, 0.0f)},
	Vertex { Point[5], N4, Vector2(0.0f, 0.0f)},
	Vertex { Point[4], N4, Vector2(0.0f, 1.0f)},
	Vertex { Point[1], N5, Vector2(0.0f, 1.0f)},
	Vertex { Point[7], N5, Vector2(1.0f, 1.0f)},
	Vertex { Point[6], N5, Vector2(1.0f, 0.0f)},
	Vertex { Point[2], N5, Vector2(0.0f, 0.0f) }
};

// clang-format on

constexpr std::array<uint32_t, 36> cube_indices {
	// Front face
	0,	1,	2, // front
	0,	2,	3, // front

	5,	6,	7, // back
	5,	7,	4, // back

	8,	9,	10, // down
	8,	10, 11, // down

	13, 14, 15, // up
	13, 15, 12, // up

	19, 16, 17, // left
	19, 17, 18, // left
	20, 21, 22, // right
	20, 22, 23 // right
};

static std::shared_ptr<MeshData> box_mesh = std::make_shared<MeshData>(
		std::vector<Vertex> { cube_vertices.begin(), cube_vertices.end() },
		std::vector<uint32_t> { cube_indices.begin(), cube_indices.end() }
);

} //namespace

PrimitiveMesh::PrimitiveMesh(const std::shared_ptr<MeshData>& mesh_data) : Super(mesh_data) {}

// A primitive is complete once constructed, so its first Ref announces it as loaded.
void PrimitiveMesh::_post_create() {
	Super::_post_create();

	if (auto it = _primitive_mesh_registry.find(get_class_name()); it != _primitive_mesh_registry.end()) {
		_rid = it->second;
	}

	ResourceRegistry::get()->on_load.execute(Ref<Resource>(this));
}

PrimitiveMesh::~PrimitiveMesh() = default;

BoxMesh::BoxMesh() : Super(box_mesh) {}

} // namespace feather
