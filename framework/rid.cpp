module;

module feather.framework;

namespace feather {

bool RID::is_valid() const {
	return id != invalid().id;
}

} //namespace feather
