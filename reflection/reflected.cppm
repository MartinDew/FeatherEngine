module;

export module feather.reflection:reflected;

import std;
import :reflection_utils;
import feather.framework;

export namespace feather {

struct FEATHER_REFLECTION_API ClassInfo;

// base class for reflected objects
class FEATHER_REFLECTION_API Reflected {
	friend class ClassDB;
	struct _class_type {};

public:
	using Type = Reflected;

	virtual ~Reflected() = default;

	constexpr static StaticString get_class_static() { return "Reflected"_ss; }
	constexpr static StaticString get_parent_name() { return ""_ss; }
	inline virtual bool is_of_type(StaticString type_name) const { return get_class_static() == type_name; }
	virtual StaticString get_class_name() = 0;
	// RefCounted objects are kept alive by the Refs and Variants that hold them.
	inline virtual bool is_ref_counted() const { return false; }
	const ClassInfo* get_class_info();
	template <is_reflected T>
	bool is_of_type() const {
		return is_of_type(T::get_class_static());
	}
};
} //namespace feather

namespace feather {

template <>
struct FType<Reflected> {
	using type = Reflected;
	using parent = void;
	static constexpr StaticString name = "Reflected"_ss;
	static constexpr StaticString parent_name = ""_ss;
	static constexpr auto properties = std::tuple {};
	static constexpr auto methods = std::tuple {};
};

} // namespace feather
