module;

module feather.resources;

import std;

namespace feather {

namespace {

// Neither map owns its resources: an entry is removed by ~Resource. Both live behind one lock, so a lookup that wins
// the race against destruction still sees a live object, and try_reference rejects one whose count already hit 0.
// Leaked on purpose, so resources freed during static destruction can still unregister.
struct Registry {
	std::mutex mutex;
	std::mt19937_64 random;
	std::unordered_map<ResourceUID, Resource*> by_uid;
	std::unordered_map<String, Resource*> by_path;

	Registry() {
		std::random_device device;
		std::seed_seq seed { device(), device(), device(), device() };
		random.seed(seed);
	}
};

Registry& registry() {
	static Registry* instance = new Registry;
	return *instance;
}

// Leaked like the registry: resources freed during static destruction still notify.
Resource::FreedDelegate& freed_delegate() {
	static Resource::FreedDelegate* instance = new Resource::FreedDelegate;
	return *instance;
}

} // namespace

Resource::Resource() {
	Registry& reg = registry();
	std::scoped_lock lock(reg.mutex);
	while (true) {
		const ResourceUID candidate { static_cast<size_t>(reg.random()) };
		if (candidate.is_valid() && reg.by_uid.emplace(candidate, this).second) {
			_uid = candidate;
			return;
		}
	}
}

Resource::~Resource() {
	{
		Registry& reg = registry();
		std::scoped_lock lock(reg.mutex);
		reg.by_uid.erase(_uid);
		if (!_cache_key.empty()) {
			auto it = reg.by_path.find(_cache_key);
			// Another resource may have taken the key over since.
			if (it != reg.by_path.end() && it->second == this)
				reg.by_path.erase(it);
		}
	}

	// Outside the registry lock, so a callback can look resources up or unsubscribe.
	freed_delegate().execute(_uid);
}

Resource::FreedListenerId Resource::on_freed(const FreedCallback& callback) {
	return freed_delegate().subscribe(callback);
}

void Resource::unregister_on_freed(FreedListenerId id) {
	freed_delegate().remove(id);
}

Ref<Resource> Resource::find_by_uid(ResourceUID uid) {
	Registry& reg = registry();
	std::scoped_lock lock(reg.mutex);
	auto it = reg.by_uid.find(uid);
	if (it == reg.by_uid.end() || !it->second->try_reference())
		return {};
	return Ref<Resource>::adopt(it->second);
}

Ref<Resource> Resource::_find_by_path(const String& key) {
	Registry& reg = registry();
	std::scoped_lock lock(reg.mutex);
	auto it = reg.by_path.find(key);
	if (it == reg.by_path.end() || !it->second->try_reference())
		return {};
	return Ref<Resource>::adopt(it->second);
}

Ref<Resource> Resource::_claim_cache_key(Resource& resource, const String& key) {
	Registry& reg = registry();
	std::scoped_lock lock(reg.mutex);
	auto it = reg.by_path.find(key);
	if (it != reg.by_path.end() && it->second->try_reference())
		return Ref<Resource>::adopt(it->second);
	resource._cache_key = key;
	reg.by_path[key] = &resource;
	return {};
}

} // namespace feather
