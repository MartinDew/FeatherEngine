module;

#include <framework/reflection_macros.h>

#ifndef FEATHER_REFLECTION_PARSER
#include "scene.gen.h"
#endif

export module feather.world:components.scene;

import std.compat;
import feather.framework;
import :ecs_defs;
import feather.reflection;
import feather.resources;

export namespace feather {

// Marks the entity at the root of a scene, whose name is the scene's name.
struct FEATHER_WORLD_API Scene {
	FSTRUCT();
};

// Relationship Tag
struct FEATHER_WORLD_API ActiveScene {
	FSTRUCT();
};

struct FEATHER_WORLD_API InScene {
	FSTRUCT();
};

// Set on the prefab made from a scene file, so an instance's IsA target tells which file it came from.
struct ScenePrefab {
	ResourceReference scene;
	// Set only when the scene's file is missing: what the instance changed, which can't be compared with the file.
	std::vector<SceneComponent> changes;
};

} //namespace feather
