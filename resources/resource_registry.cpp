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

ResourceUID ResourceRegistry::_generate_uid() {
	while (true) {
		const ResourceUID uid { static_cast<size_t>(_random() >> 1) };
		if (uid.is_valid() && !_resources.contains(uid) && !_path_by_uid.contains(uid))
			return uid;
	}
}

ResourceUID ResourceRegistry::_add(Resource& resource) {
	std::scoped_lock lock(_mutex);
	const ResourceUID uid = _generate_uid();
	_resources[uid] = Entry { .resource = &resource };
	return uid;
}

void ResourceRegistry::_remove(Resource& resource) {
	const ResourceUID uid = resource._uid;
	{
		std::scoped_lock lock(_mutex);
		auto it = _resources.find(uid);
		// Two resources share a uid when their file is loaded again before the first is removed; the uid stays in use.
		if (it == _resources.end() || it->second.resource != &resource)
			return;
		_resources.erase(it);
	}
	on_unload.execute(uid);
}

void ResourceRegistry::_set_path_uid_locked(const String& key, ResourceUID uid) {
	if (auto it = _uid_by_path.find(key); it != _uid_by_path.end())
		_path_by_uid.erase(it->second);
	if (auto it = _path_by_uid.find(uid); it != _path_by_uid.end())
		_uid_by_path.erase(it->second);
	_uid_by_path[key] = uid;
	_path_by_uid[uid] = key;
}

void ResourceRegistry::_set_path_uid(const String& key, ResourceUID uid) {
	std::scoped_lock lock(_mutex);
	_set_path_uid_locked(key, uid);
}

ResourceUID ResourceRegistry::_get_path_uid(const String& key) {
	std::scoped_lock lock(_mutex);
	if (auto it = _uid_by_path.find(key); it != _uid_by_path.end())
		return it->second;
	const ResourceUID uid = _generate_uid();
	_set_path_uid_locked(key, uid);
	return uid;
}

void ResourceRegistry::_set_resource_uid(Resource& resource, ResourceUID uid) {
	// Declared before the lock: releasing it may free the resource, which locks the registry.
	Ref<Resource> current;
	std::scoped_lock lock(_mutex);
	if (resource._uid == uid)
		return;
	_resources.erase(resource._uid);
	resource._uid = uid;
	Entry& entry = _resources[uid];
	// A live resource keeps the entry; _cache() decides between the two once this one is loaded.
	if (entry.resource && entry.resource->try_reference())
		current = Ref<Resource>::adopt(entry.resource);
	else
		entry = Entry { .resource = &resource };
}

Path ResourceRegistry::get_path(ResourceUID uid) {
	std::scoped_lock lock(_mutex);
	auto it = _path_by_uid.find(uid);
	return it == _path_by_uid.end() ? Path() : Path(it->second.view());
}

// A resource stays in the map until ~Resource removes it, so a lookup can find one that is being destroyed;
// try_reference refuses it because its count is already 0.
Ref<Resource> ResourceRegistry::get_by_uid(ResourceUID uid) {
	std::scoped_lock lock(_mutex);
	auto it = _resources.find(uid);
	if (it == _resources.end() || !it->second.resource->try_reference())
		return {};
	return Ref<Resource>::adopt(it->second.resource);
}

Ref<Resource> ResourceRegistry::_get_by_path(const String& key) {
	std::scoped_lock lock(_mutex);
	auto path = _uid_by_path.find(key);
	if (path == _uid_by_path.end())
		return {};
	auto it = _resources.find(path->second);
	if (it == _resources.end() || !it->second.is_cached || !it->second.resource->try_reference())
		return {};
	return Ref<Resource>::adopt(it->second.resource);
}

Ref<Resource> ResourceRegistry::_cache(Resource& resource) {
	std::scoped_lock lock(_mutex);
	Entry& entry = _resources[resource._uid];
	if (entry.is_cached && entry.resource->try_reference())
		return Ref<Resource>::adopt(entry.resource);
	entry = Entry { .resource = &resource, .is_cached = true };
	return Ref<Resource>(&resource);
}

} // namespace feather
