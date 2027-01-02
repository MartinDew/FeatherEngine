module;

#include <framework/reflection_macros.h>

#include <flecs.h>
#include <flecs/addons/cpp/world.hpp>

#ifndef FEATHER_REFLECTION_PARSER
#include "world_sim.gen.h"
#endif

export module feather.world:world_sim;

import std;
import feather.framework;
import :simulation;
import :components.scene;
import :ecs_defs;
import :entity_handle;
import :world_ecs;
import feather.reflection;
import feather.resources;

export namespace feather {

class FEATHER_WORLD_API WorldSim final : public Simulation, public Singleton<WorldSim> {
	FCLASS();

	World _world;
	Entity _current_scene;

	struct CachedPrefab {
		// Held so that loading the file again returns the data the prefab was made from.
		Ref<SceneResource> resource;
		Entity prefab;
	};
	std::unordered_map<RID, CachedPrefab> _scene_prefabs;
	// Scenes whose entities are being created, innermost last. Meeting one again means that it contains itself.
	std::vector<RID> _scenes_in_creation;

	ClassDB::subclass_delegate_t::id_t _subclass_delegate_id = -1;
	ClassDB::subclass_delegate_t::id_t _class_delegate_id = -1;

	// In world_sim.h, private section:
	bool _is_in_scene(flecs::entity e, Entity scene) const;

	[[method]]
	static void _register_settings();

	// Null, with an error printed, when the file isn't a scene that can be read.
	static Ref<SceneResource> _load_scene_resource(const String& path);
	// The prefab for a scene file, made the first time it is asked for. Invalid when the scene contains itself.
	Entity _get_scene_prefab(const Ref<SceneResource>& resource);
	// Gives `entity` what `record` describes. False when a scene contains itself, which leaves `entity` half filled.
	bool _fill_entity(Entity entity, const SceneEntity& record);
	void _open_startup_scene();

protected:
	template <std::derived_from<class EcsModule> T>
	void _import_feature() {
		_world.import<T>();
	}

public:
	// Opened when the engine starts.
	static constexpr Setting<String> startup_scene_setting { "application/startup_scene" };

	const EcsTimer fixed_tick;

	WorldSim();
	~WorldSim() override;

	void init() override;

	void update(double delta) override;

	[[nodiscard]] inline Entity& get_current_scene() { return _current_scene; }

	[[nodiscard]]
	Entity create_scene(const String& name) const;

	// The world this simulation owns; the one scripts reach.
	[[method]] [[nodiscard]] inline World* get_world() { return &_world; }

	void add_to_scene(Entity entity) const;

	template <class... T>
	flecs::system_builder<T...>& execute_fixed(flecs::system_builder<T...>& system) {
		return system.tick_source(fixed_tick);
	}

	void set_active_scene(Entity scene);

	// Writes the scene and everything under it to a .fscene file. False, with an error printed and the file untouched,
	// when something in the scene can't be saved.
	[[method]]
	bool save_scene(const EntityHandle& scene, const String& path);
	// Creates the scene a file describes, without making it the active one. Invalid when it can't be read.
	[[method]]
	EntityHandle open_scene(const String& path);
	// Adds a scene file under `parent`, or under the current scene when that is invalid, as an instance that is saved
	// as a reference to the file. An empty name uses the scene's. Invalid when the file can't be read.
	[[method]]
	EntityHandle instantiate_scene(const String& path, const EntityHandle& parent = {}, const String& name = "");

	// Build a query scoped to the active scene
	template <class... TComps>
	auto scene_query() {
		return _world.query_builder<TComps...>().template with<ActiveScene>().up(flecs::ChildOf).build();
	}
};

} //namespace feather
