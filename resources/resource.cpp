module;

module feather.resources;

namespace feather {

Resource::Resource() : _uid { ResourceRegistry::get()->_add(*this) } {}

Resource::~Resource() {
	ResourceRegistry::get()->_remove(_uid);
}

} // namespace feather
