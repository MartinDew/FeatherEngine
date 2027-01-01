module;

module feather.resources;

namespace feather {

Resource::Resource() : _rid { ResourceRegistry::get()->_add(*this) } {}

void Resource::_before_destroy()
{
    Super::_before_destroy();
    ResourceRegistry::get()->_remove(*this);
}

// Covers resources no Ref releases; does nothing for one _before_destroy already removed.
Resource::~Resource() {
	ResourceRegistry::get()->_remove(*this);
}

} // namespace feather
