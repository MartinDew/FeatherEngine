module;

module feather.framework;

namespace feather {

bool ResourceUID::is_valid() const {
	return id != invalid().id;
}

} //namespace feather
