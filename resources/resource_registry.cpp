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

ResourceUID ResourceRegistry::_add(Resource& resource) {
	std::scoped_lock lock(_mutex);
	while (true) {
		const ResourceUID uid { static_cast<size_t>(_random()) };
		if (uid.is_valid() && _resources.try_emplace(uid, Entry { .resource = &resource }).second)
			return uid;
	}
}

void ResourceRegistry::_remove(ResourceUID uid) {
	{
		std::scoped_lock lock(_mutex);
		auto it = _resources.find(uid);
		const Entry& entry = it->second;
		auto cached = _by_path.find(entry.path_key);
		// Another resource takes the path over when it is loaded again before this one is removed.
		if (cached != _by_path.end() && cached->second == entry.resource)
			_by_path.erase(cached);
		_resources.erase(it);
	}
	on_unload.execute(uid);
}

// A resource stays in the maps until ~Resource removes it, so a lookup can find one that is being destroyed;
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
	auto it = _by_path.find(key);
	if (it == _by_path.end() || !it->second->try_reference())
		return {};
	return Ref<Resource>::adopt(it->second);
}

Ref<Resource> ResourceRegistry::_claim_path(Resource& resource, const String& key) {
	std::scoped_lock lock(_mutex);
	auto it = _by_path.find(key);
	if (it != _by_path.end() && it->second->try_reference())
		return Ref<Resource>::adopt(it->second);
	_resources.at(resource._uid).path_key = key;
	_by_path[key] = &resource;
	return Ref<Resource>(&resource);
}

} // namespace feather
