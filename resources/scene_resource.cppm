module;

#include <framework/reflection_macros.h>

#ifndef FEATHER_REFLECTION_PARSER
#include "scene_resource.gen.h"
#endif

export module feather.resources:scene_resource;

import std.compat;
import feather.framework;
import feather.reflection;
import :resource;

export namespace feather {

// How a saved file names a resource that has a file of its own.
struct FEATHER_RESOURCES_API ResourceReference {
	RID rid;
	// Where the file was when this was saved; used only when no file has the RID any more.
	String path;

	// An error when nothing could find the resource again in a later run.
	static std::expected<ResourceReference, String> create_from_resource(Resource& resource);

	bool is_valid() const { return rid.is_valid(); }
	// The file this refers to, or empty when neither the RID nor the path leads to one.
	String find_file() const;
	// Null, with an error printed, when the file can't be found or loaded.
	Ref<Resource> load() const;

	bool operator==(const ResourceReference& other) const;
};

// The properties of a reflected instance that differ from some base instance of the same class.
struct FEATHER_RESOURCES_API SceneComponent {
	String class_name;
	std::vector<std::pair<String, Variant>> properties;

	// `value` and `base` are instances of one class. Only properties that can be both read and written are compared.
	static SceneComponent create_from_difference(const Variant& value, const Variant& base);
	// Sets the properties on `value` and returns the names of those it refused.
	std::vector<String> apply_to(Variant& value) const;

	bool operator==(const SceneComponent& other) const;
};

// An entity as a scene file describes it.
struct FEATHER_RESOURCES_API SceneEntity {
	// Empty for an entity without a name; otherwise unique among its siblings.
	String name;
	// Set when the entity is an instance of another scene: `components` then holds its differences from that scene's
	// root, and `children` is empty because they come from that scene.
	ResourceReference scene;
	std::vector<SceneComponent> components;
	std::vector<SceneEntity> children;

	bool operator==(const SceneEntity& other) const;
};

// The contents of a scene file. It holds no ECS data, so it can be loaded on any thread while no class is
// being registered.
class FEATHER_RESOURCES_API SceneResource : public Resource {
	FCLASS();

	SceneEntity _root;
	bool _is_loaded = false;

public:
	SceneResource() = default;

	// The scene's own entity, whose children are the scene's entities.
	const SceneEntity& get_root() const { return _root; }
	void set_root(SceneEntity root);

	// False when the file couldn't be read.
	bool is_loaded() override { return _is_loaded; }
};

} // namespace feather
