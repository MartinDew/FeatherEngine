module feather.resources;

import std.compat;

namespace feather {

ResourceRegistry::ResourceRegistry() {
	std::random_device device;
	std::seed_seq seed { device(), device(), device(), device() };
	_random.seed(seed);
}

ResourceRegistry* ResourceRegistry::get() {
	// Never destroyed: resources held by statics are freed after the engine's services, and still unregister here.
	static ResourceRegistry* instance = new ResourceRegistry;
	return instance;
}

RID ResourceRegistry::_generate_rid_unchecked() {
	fassert(_mutex.is_locked(), "ResourceRegistry: _mutex must be locked by the caller");
	while (true) {
		const RID rid { static_cast<size_t>(_random() >> 1) };
		if (rid.is_valid() && !_resources.contains(rid) && !_path_by_rid.contains(rid))
			return rid;
	}
}

RID ResourceRegistry::_add(Resource& resource) {
	std::scoped_lock lock(_mutex);
	const RID rid = _generate_rid_unchecked();
	_resources[rid] = Entry { .resource = &resource };
	return rid;
}

void ResourceRegistry::_remove(Resource& resource) {
	const RID rid = resource._rid;
	// Resources that share a RID still have their own SID. ~Resource sees an invalid one, so each is reported once.
	if (const SID sid = resource.get_sid(); sid.is_valid())
		on_unload.execute(sid);
	{
		std::scoped_lock lock(_mutex);
		auto it = _resources.find(rid);
		// Two resources share a RID when their file is loaded again, from the same place or after a move, before the
		// first is removed; the RID stays in use.
		if (it == _resources.end() || it->second.resource != &resource)
			return;
		_resources.erase(it);
	}

	if (rid.is_valid())
		on_unload_rid.execute(rid);
}

void ResourceRegistry::_set_path_rid_unchecked(const String& engine_path, RID rid) {
	fassert(_mutex.is_locked(), "ResourceRegistry: _mutex must be locked by the caller");
	if (auto it = _rid_by_path.find(engine_path); it != _rid_by_path.end())
		_path_by_rid.erase(it->second);
	if (auto it = _path_by_rid.find(rid); it != _path_by_rid.end() && it->second != engine_path) {
		_rid_by_path.erase(it->second);
		// A resource still held from the old path has that file's data, so it can't stand in for this one.
		if (auto held = _resources.find(rid); held != _resources.end())
			held->second.is_reusable = false;
	}
	_rid_by_path[engine_path] = rid;
	_path_by_rid[rid] = engine_path;
}

void ResourceRegistry::_set_path_rid(const String& engine_path, RID rid) {
	std::scoped_lock lock(_mutex);
	_set_path_rid_unchecked(engine_path, rid);
}

RID ResourceRegistry::_get_path_rid(const String& engine_path) {
	std::scoped_lock lock(_mutex);
	if (auto it = _rid_by_path.find(engine_path); it != _rid_by_path.end())
		return it->second;
	const RID rid = _generate_rid_unchecked();
	_set_path_rid_unchecked(engine_path, rid);
	return rid;
}

void ResourceRegistry::_set_resource_rid(Resource& resource, RID rid) {
	// Declared before the lock: releasing it may free the resource, which locks the registry.
	Ref<Resource> current;
	std::scoped_lock lock(_mutex);
	if (resource._rid == rid)
		return;
	_resources.erase(resource._rid);
	resource._rid = rid;
	Entry& entry = _resources[rid];
	// A live resource keeps the entry; _register_loaded_resource() picks one of the two once this one is loaded.
	if (entry.resource && entry.resource->try_reference())
		current = Ref<Resource>::adopt(entry.resource);
	else
		entry = Entry { .resource = &resource };
}

String ResourceRegistry::get_path(RID rid) {
	std::scoped_lock lock(_mutex);
	auto it = _path_by_rid.find(rid);
	return it == _path_by_rid.end() ? String() : it->second;
}

// A resource stays in the map until ~Resource removes it, so a lookup can find one that is being destroyed;
// try_reference refuses it because its count is already 0.
Ref<Resource> ResourceRegistry::get_by_rid(RID rid) {
	std::scoped_lock lock(_mutex);
	auto it = _resources.find(rid);
	if (it == _resources.end() || !it->second.resource->try_reference())
		return {};
	return Ref<Resource>::adopt(it->second.resource);
}

Ref<Resource> ResourceRegistry::_get_by_path(const String& engine_path) {
	std::scoped_lock lock(_mutex);
	auto path = _rid_by_path.find(engine_path);
	if (path == _rid_by_path.end())
		return {};
	auto it = _resources.find(path->second);
	if (it == _resources.end() || !it->second.is_reusable || !it->second.resource->try_reference())
		return {};
	return Ref<Resource>::adopt(it->second.resource);
}

Ref<Resource> ResourceRegistry::_register_loaded_resource(Resource& resource) {
	std::scoped_lock lock(_mutex);
	Entry& entry = _resources[resource._rid];
	if (entry.is_reusable && entry.resource->try_reference())
		return Ref<Resource>::adopt(entry.resource);
	entry = Entry { .resource = &resource, .is_reusable = true };
	return Ref<Resource>(&resource);
}

} // namespace feather
