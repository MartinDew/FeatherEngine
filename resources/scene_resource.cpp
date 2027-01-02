module feather.resources;

import std.compat;

namespace feather {

std::expected<ResourceReference, String> ResourceReference::create_from_resource(Resource& resource) {
	const RID rid = resource.get_rid();
	const String path = ResourceRegistry::get()->get_path(rid);
	if (path.empty())
		return std::unexpected(String("it has no file"));
	if (!FileSystem::get()->is_within_project(path))
		return std::unexpected(String::format("'{}' is outside the project, so its RID is never saved", path));
	return ResourceReference { .rid = rid, .path = path };
}

String ResourceReference::find_file() const {
	const auto& fs = *FileSystem::get();
	if (const String current = ResourceRegistry::get()->get_path(rid); !current.empty() && fs.is_file(current))
		return current;
	if (path.empty() || !fs.is_file(path))
		return {};
	std::println(std::cerr, "warning: no file has RID {}, using '{}' from its saved path", rid.id, path);
	return path;
}

Ref<Resource> ResourceReference::load() const {
	const String file = find_file();
	if (file.empty()) {
		std::println(std::cerr, "error: no resource has RID {}, and its saved path '{}' has no file", rid.id, path);
		return nullptr;
	}
	return ResourceLoader::get()->load(file);
}

bool ResourceReference::operator==(const ResourceReference& other) const = default;

SceneComponent SceneComponent::create_from_difference(const Variant& value, const Variant& base) {
	const ClassInfo* value_info = value.get_instance().info;
	fassert(value_info && value_info == base.get_instance().info, "Only instances of one class can be compared");

	SceneComponent component { .class_name = value_info->name };
	std::vector<StaticString> seen;
	// What Resource declares is the identity of one object (its path), not part of its contents.
	for (const ClassInfo* info = value_info; info && info->name != Resource::get_class_static();
		 info = info->parent_info)
	{
		for (const ClassInfo::Property& property : info->properties) {
			// A derived class's property hides its parent's.
			if (std::ranges::contains(seen, property.name))
				continue;
			seen.push_back(property.name);
			if (!property.getter || !property.setter)
				continue;
			Variant current = value.get_internal(property.name);
			if (current != base.get_internal(property.name))
				component.properties.emplace_back(property.name, std::move(current));
		}
	}
	return component;
}

std::vector<String> SceneComponent::apply_to(Variant& value) const {
	std::vector<String> refused;
	for (const auto& [name, property] : properties) {
		if (!value.set_internal(name, property))
			refused.push_back(name);
	}
	return refused;
}

bool SceneComponent::operator==(const SceneComponent& other) const = default;

bool SceneEntity::operator==(const SceneEntity& other) const = default;

void SceneResource::set_root(SceneEntity root) {
	_root = std::move(root);
	_is_loaded = true;
}

} // namespace feather
