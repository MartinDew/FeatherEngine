module;

module feather.framework;

namespace feather {

bool SID::is_valid() const {
	return id != invalid().id;
}

} //namespace feather
