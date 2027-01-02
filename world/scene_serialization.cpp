module;

#include <flecs.h>

module feather.world;

import std.compat;

namespace feather {

namespace {

// The scene prefab an entity is an instance of, or an invalid entity.
Entity get_source_prefab(Entity entity) {
	for (int32_t index = 0;; ++index) {
		const Entity target = entity.target(flecs::IsA, index);
		if (!target || target.has<ScenePrefab>())
			return target;
	}
}

String find_free_name(const World& world, Entity parent, const String& name) {
	const auto is_taken = [&](const String& candidate) {
		return ecs_lookup_child(world.c_ptr(), parent.id(), candidate.c_str()) != 0;
	};
	String candidate = name;
	for (size_t number = 2; !candidate.empty() && is_taken(candidate); ++number)
		candidate = String::format("{} {}", name, number);
	return candidate;
}

// Whether any of the entities is an instance of the scene file, directly or through another scene. Files are compared
// by engine path, which also recognizes a reference to a file that doesn't exist yet.
bool uses_scene(const std::vector<SceneEntity>& entities, const String& engine_path, std::vector<String>& visited) {
	return std::ranges::any_of(entities, [&](const SceneEntity& entity) {
		if (!entity.scene.is_valid())
			return uses_scene(entity.children, engine_path, visited);
		const String file = entity.scene.find_file();
		const String used = FileSystem::get()->to_engine_path(file.empty() ? entity.scene.path : file);
		if (used == engine_path)
			return true;
		if (file.empty() || std::ranges::contains(visited, used))
			return false;
		visited.push_back(used);
		const auto resource = ResourceLoader::get()->load<SceneResource>(file);
		return resource && uses_scene(resource->get_root().children, engine_path, visited);
	});
}

// Describes entities of a world as scene records.
class SceneCollector {
	const World& _world;
	// Off while collecting only to compare, so that nothing is reported twice.
	bool _reports = true;

	void _warn(Entity entity, std::string_view message) const {
		if (_reports)
			std::println(std::cerr, "warning: '{}': {}", entity.path(".", "").c_str(), message);
	}

	void _collect_components(Entity entity, Entity prefab, SceneEntity& record) const {
		const EntityHandle handle(entity);
		entity.each([&](flecs::id id) {
			if (id.is_pair()) {
				const flecs::entity_t relation = id.first().id();
				if (relation != flecs::ChildOf && relation != flecs::IsA && relation != ecs_id(EcsIdentifier))
					_warn(entity, std::format("the relationship {} isn't saved", id.str().c_str()));
				return;
			}
			// The component itself has an id of its own; a flagged one only records that it is switched off.
			if (id.has_flags()) {
				_warn(entity, std::format("the state {} isn't saved", id.str().c_str()));
				return;
			}
			const Entity component = id.entity();
			if (component == flecs::Prefab || component == _world.id<Scene>() ||
				component == _world.id<ActiveScene>() || component == _world.id<ScenePrefab>())
				return;
			const ClassInfo* info = _world.get_component_class_info(component);
			if (!info) {
				_warn(entity, std::format("{} isn't a reflected component and isn't saved", component.name().c_str()));
				return;
			}

			if (!info->is_empty && !info->can_copy()) {
				_warn(entity, std::format("{} can't be copied and isn't saved", info->name));
				return;
			}

			const bool is_in_prefab = prefab && prefab.has(component);
			SceneComponent saved { .class_name = info->name };
			if (!info->is_empty) {
				const Variant base =
						is_in_prefab ? EntityHandle(prefab).get_component(component) : Variant::default_value(*info);
				saved = SceneComponent::create_from_difference(handle.get_component(component), base);
			}
			if (!is_in_prefab || !saved.properties.empty())
				record.components.push_back(std::move(saved));
		});
		std::ranges::sort(record.components, {}, &SceneComponent::class_name);

		if (!prefab)
			return;
		prefab.each([&](flecs::id id) {
			if (!id.is_pair() && !id.has_flags() && _world.get_component_class_info(id.entity()) && !entity.has(id))
				_warn(entity, std::format("removing {} from a scene instance isn't saved", id.entity().name().c_str()));
		});
	}

	// Adds the properties listed in `changes` that have their default value again, which a comparison with the default
	// leaves out.
	void _add_default_properties(
			std::vector<SceneComponent>& components,
			const std::vector<SceneComponent>& changes
	) const {
		for (SceneComponent& component : components) {
			const auto change = std::ranges::find(changes, component.class_name, &SceneComponent::class_name);
			if (change == changes.end() || change->properties.empty())
				continue;
			const ClassInfo& info = *_world.get_component_class_info(_world.get_component(component.class_name));
			const Variant base = Variant::default_value(info);
			for (const auto& [name, value] : change->properties) {
				if (!std::ranges::contains(component.properties, name, &std::pair<String, Variant>::first))
					component.properties.emplace_back(name, base.get_internal(name));
			}
		}
	}

	std::vector<SceneEntity> _collect_children(Entity parent) const {
		std::vector<Entity> children;
		parent.children([&children](Entity child) { children.push_back(child); });
		std::vector<std::pair<std::string, SceneEntity>> sorted;
		sorted.reserve(children.size());
		for (Entity child : children) {
			SceneEntity record = collect(child);
			// Entities without a name are ordered by their contents, because flecs reuses ids in any order.
			std::string contents;
			if (record.name.empty())
				contents =
						JsonSerializer::serialize_scene({ .children = { record } }).value_or(String()).to_std_string();
			sorted.emplace_back(std::move(contents), std::move(record));
		}
		std::ranges::sort(sorted, [](const auto& a, const auto& b) {
			return std::tie(a.second.name, a.first) < std::tie(b.second.name, b.first);
		});
		std::vector<SceneEntity> records;
		records.reserve(sorted.size());
		for (auto& [contents, record] : sorted)
			records.push_back(std::move(record));
		return records;
	}

public:
	explicit SceneCollector(const World& world) : _world { world } {}

	SceneEntity collect(Entity entity) const {
		SceneEntity record { .name = entity.name().c_str() };
		const Entity prefab = get_source_prefab(entity);
		_collect_components(entity, prefab, record);
		if (!prefab) {
			record.children = _collect_children(entity);
			return record;
		}

		const ScenePrefab& source = prefab.get<ScenePrefab>();
		record.scene = source.scene;
		_add_default_properties(record.components, source.changes);
		// The file may have moved since the prefab was made.
		if (const String path = ResourceRegistry::get()->get_path(record.scene.rid); !path.empty())
			record.scene.path = path;
		SceneCollector quiet(_world);
		quiet._reports = false;
		if (quiet._collect_children(entity) != quiet._collect_children(prefab))
			_warn(entity, "changes to the children of a scene instance aren't saved");
		return record;
	}
};

} // namespace

void WorldSim::_register_settings() {
	EngineSettings::get()->register_setting(
			{
					.name = String(startup_scene_setting.get_name()),
					.default_value = Variant(String()),
					.description = "Scene file to open when the engine starts",
			}
	);
}

Ref<SceneResource> WorldSim::_load_scene_resource(const String& path) {
	auto resource = ResourceLoader::get()->load<SceneResource>(path);
	// Loading reports a file it can't read or parse.
	if (resource && resource->is_loaded())
		return resource;
	std::println(std::cerr, "error: '{}' can't be used as a scene", path);
	return nullptr;
}

Entity WorldSim::_get_scene_prefab(const Ref<SceneResource>& resource) {
	const RID rid = resource->get_rid();
	if (auto it = _scene_prefabs.find(rid); it != _scene_prefabs.end())
		return it->second.prefab;
	if (std::ranges::contains(_scenes_in_creation, rid)) {
		std::println(std::cerr, "error: the scene '{}' contains itself", resource->get_path());
		return {};
	}

	const String path = ResourceRegistry::get()->get_path(rid);
	Entity prefab = _world.entity().add(flecs::Prefab).set<ScenePrefab>({ { .rid = rid, .path = path } });
	_scenes_in_creation.push_back(rid);
	const bool is_filled = _fill_entity(prefab, resource->get_root());
	_scenes_in_creation.pop_back();
	if (!is_filled) {
		prefab.destruct();
		return {};
	}
	_scene_prefabs[rid] = { resource, prefab };
	return prefab;
}

bool WorldSim::_fill_entity(Entity entity, const SceneEntity& record) {
	if (record.scene.is_valid()) {
		Entity prefab;
		const String file = record.scene.find_file();
		if (const auto resource = file.empty() ? nullptr : _load_scene_resource(file)) {
			prefab = _get_scene_prefab(resource);
			if (!prefab)
				return false;
		}
		else {
			// An empty stand-in, so that saving again keeps the reference to the missing file.
			std::println(
					std::cerr,
					"warning: '{}' is empty, because its scene '{}' can't be loaded",
					record.name,
					record.scene.path
			);
			prefab = _world.entity().add(flecs::Prefab).set<ScenePrefab>({ record.scene, record.components });
		}
		entity.is_a(prefab);
	}

	EntityHandle handle(entity);
	for (const SceneComponent& saved : record.components) {
		const Entity component = _world.get_component(saved.class_name);
		const ClassInfo* info = _world.get_component_class_info(component);
		if (!info || component == _world.id<Scene>() || component == _world.id<ActiveScene>()) {
			std::println(
					std::cerr,
					"warning: '{}': {} can't be loaded from a file, skipping it",
					record.name,
					saved.class_name
			);
			continue;
		}
		if (info->is_empty) {
			handle.add(component);
			continue;
		}
		Variant value = handle.has(component) ? handle.get_component(component) : Variant::default_value(*info);
		for (const String& property : saved.apply_to(value))
			std::println(
					std::cerr,
					"warning: '{}': {}.{} doesn't accept its saved value, skipping it",
					record.name,
					saved.class_name,
					property
			);
		handle.set_component(component, value);
	}

	return std::ranges::all_of(record.children, [&](const SceneEntity& child_record) {
		Entity child = _world.entity().child_of(entity);
		if (!child_record.name.empty())
			child.set_name(child_record.name.c_str());
		return _fill_entity(child, child_record);
	});
}

bool WorldSim::save_scene(const EntityHandle& scene, const String& path) {
	if (_world.is_readonly()) {
		std::println(std::cerr, "error: a scene can't be saved while systems are running");
		return false;
	}
	if (!scene.is_valid() || !Entity(scene).has<Scene>()) {
		std::println(std::cerr, "error: only an entity with the Scene tag can be saved to '{}'", path);
		return false;
	}
	if (path.get_extension() != "fscene") {
		std::println(std::cerr, "error: a scene file needs the extension .fscene: '{}'", path);
		return false;
	}

	const SceneEntity root = SceneCollector(_world).collect(scene);
	auto& fs = *FileSystem::get();
	std::vector<String> visited;
	if (uses_scene(root.children, fs.to_engine_path(path), visited)) {
		std::println(std::cerr, "error: saving to '{}' would make the scene contain itself", path);
		return false;
	}
	const auto text = JsonSerializer::serialize_scene(root);
	if (!text) {
		std::println(std::cerr, "error: can't save the scene to '{}': {}", path, text.error());
		return false;
	}
	if (!fs.write_text(path, *text)) {
		std::println(std::cerr, "error: can't write '{}'", path);
		return false;
	}

	// Instances keep the prefab they were made from, and later ones get new prefabs. All are dropped, because any of
	// them may contain this scene.
	_scene_prefabs.clear();
	// Loading a new file also gives it its RID. One that is in use elsewhere keeps its old data until told otherwise,
	// and gets resources of its own rather than those of the live scene.
	if (const auto resource = ResourceLoader::get()->load<SceneResource>(path)) {
		if (auto saved = JsonSerializer::parse_scene(*text, path))
			resource->set_root(std::move(*saved));
	}
	return true;
}

EntityHandle WorldSim::open_scene(const String& path) {
	if (_world.is_readonly()) {
		std::println(std::cerr, "error: '{}' can't be opened while systems are running", path);
		return {};
	}
	const auto resource = _load_scene_resource(path);
	if (!resource)
		return {};

	SceneEntity root = resource->get_root();
	// Parsed again while anything else uses it, so that editing this scene's embedded resources doesn't change
	// instances.
	if (resource->get_reference_count() > 1) {
		const auto text = FileSystem::get()->read_text(path);
		auto parsed = text ? JsonSerializer::parse_scene(*text, path) : std::unexpected(String("it can't be read"));
		if (!parsed) {
			std::println(std::cerr, "error: can't open '{}': {}", path, parsed.error());
			return {};
		}
		root = std::move(*parsed);
	}
	Entity scene = _world.entity();
	if (const String name = find_free_name(_world, {}, root.name); !name.empty())
		scene.set_name(name.c_str());
	scene.add<Scene>();
	_scenes_in_creation.push_back(resource->get_rid());
	const bool is_filled = _fill_entity(scene, root);
	_scenes_in_creation.pop_back();
	if (!is_filled) {
		scene.destruct();
		return {};
	}
	return scene;
}

EntityHandle WorldSim::instantiate_scene(const String& path, const EntityHandle& parent, const String& name) {
	if (_world.is_readonly()) {
		std::println(std::cerr, "error: '{}' can't be added while systems are running", path);
		return {};
	}
	const auto resource = _load_scene_resource(path);
	const Entity prefab = resource ? _get_scene_prefab(resource) : Entity();
	if (!prefab)
		return {};

	const Entity owner = parent.is_valid() ? Entity(parent) : _current_scene;
	if (!owner) {
		std::println(std::cerr, "error: there is no scene to add '{}' to", path);
		return {};
	}
	Entity instance = _world.entity().child_of(owner);
	const String free_name = find_free_name(_world, owner, name.empty() ? resource->get_root().name : name);
	if (!free_name.empty())
		instance.set_name(free_name.c_str());
	return instance.is_a(prefab);
}

void WorldSim::_open_startup_scene() {
	const String path = startup_scene_setting.get();
	if (path.empty())
		return;
	Entity empty_scene = _current_scene;
	const String empty_scene_name = empty_scene.name().c_str();
	// Frees the name, which the file's scene may have too.
	empty_scene.set_name(nullptr);
	const EntityHandle scene = open_scene(path);
	if (!scene.is_valid()) {
		empty_scene.set_name(empty_scene_name.c_str());
		return;
	}
	set_active_scene(scene);
	// A module may have put entities in it while it was the only scene.
	if (EntityHandle(empty_scene).get_children().empty())
		empty_scene.destruct();
	else
		empty_scene.set_name(find_free_name(_world, {}, empty_scene_name).c_str());
}

} // namespace feather
