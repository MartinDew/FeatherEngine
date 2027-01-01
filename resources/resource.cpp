module;

module feather.resources;

namespace feather {

Resource::Resource() : _rid { ResourceRegistry::get()->_add(*this) } {}

void Resource::_before_destroy()
{
    Super::_before_destroy();
    ResourceRegistry::get()->_remove(*this);
}

Resource::~Resource() {
}

} // namespace feather
