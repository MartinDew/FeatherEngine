module feather.reflection;

import std;

namespace feather {

namespace {

void* allocate_value(const ClassInfo& info) {
	if (info.alignment > __STDCPP_DEFAULT_NEW_ALIGNMENT__) {
		return ::operator new(info.size, std::align_val_t { info.alignment });
	}
	return ::operator new(info.size);
}

void free_value(void* ptr, const ClassInfo& info) noexcept {
	if (info.alignment > __STDCPP_DEFAULT_NEW_ALIGNMENT__) {
		::operator delete(ptr, info.size, std::align_val_t { info.alignment });
	}
	else {
		::operator delete(ptr, info.size);
	}
}

} // namespace

ValueBox::ValueBox(const ClassInfo& info, const void* src) {
	fassert(info.is_value_type && (src ? info.can_copy() : info.can_create()),
			src ? "Boxing a value type that can't be copied" : "Boxing a value type that can't be default-constructed");
	void* data = allocate_value(info);
	if (!src) {
		if (info.lifecycle.default_construct) {
			info.lifecycle.default_construct(data, 1);
		}
		else {
			std::memset(data, 0, info.size);
		}
	}
	else if (info.lifecycle.copy_construct) {
		info.lifecycle.copy_construct(data, src, 1);
	}
	else {
		std::memcpy(data, src, info.size);
	}
	_info = &info;
	_data = data;
}

ValueBox::ValueBox(const ValueBox& other) : ValueBox(other._info ? ValueBox(*other._info, other._data) : ValueBox()) {}

ValueBox::ValueBox(ValueBox&& other) noexcept
		: _info { std::exchange(other._info, nullptr) }
		, _data { std::exchange(other._data, nullptr) } {}

ValueBox& ValueBox::operator=(const ValueBox& other) {
	if (this != &other) {
		*this = ValueBox(other);
	}
	return *this;
}

ValueBox& ValueBox::operator=(ValueBox&& other) noexcept {
	if (this != &other) {
		_destroy();
		_info = std::exchange(other._info, nullptr);
		_data = std::exchange(other._data, nullptr);
	}
	return *this;
}

ValueBox::~ValueBox() {
	_destroy();
}

void ValueBox::_destroy() noexcept {
	if (_data) {
		if (_info->lifecycle.destruct) {
			_info->lifecycle.destruct(_data, 1);
		}
		free_value(_data, *_info);
	}
	_info = nullptr;
	_data = nullptr;
}

bool ValueBox::is_class(StaticString name) const noexcept {
	return _info && _info->name == name;
}

bool ValueBox::operator==(const ValueBox& other) const {
	if (_info != other._info) {
		return false;
	}
	if (!_info) {
		return true;
	}
	if (_info->lifecycle.equals) {
		return _info->lifecycle.equals(_data, other._data);
	}
	// With nothing to compare by, two distinct boxes are never assumed equal.
	bool compared = false;
	for (const ClassInfo::Property& property : _info->properties) {
		if (property.getter) {
			if (property.getter(_data) != property.getter(other._data)) {
				return false;
			}
			compared = true;
		}
	}
	return compared || _data == other._data;
}

const ClassInfo* Variant::_find_class_info(StaticString name) {
	return ClassDB::get_class_info(name);
}

namespace {

template <class TVisit>
bool visit_builtin_type(VariantType type, TVisit&& visit) {
	switch (type) {
	case VariantType::VECTOR2:
		visit(std::type_identity<Vector2> {});
		return true;
	case VariantType::VECTOR3:
		visit(std::type_identity<Vector3> {});
		return true;
	case VariantType::VECTOR4:
		visit(std::type_identity<Vector4> {});
		return true;
	case VariantType::QUATERNION:
		visit(std::type_identity<Quaternion> {});
		return true;
	case VariantType::COLOR:
		visit(std::type_identity<Color> {});
		return true;
	case VariantType::MATRIX:
		visit(std::type_identity<Matrix> {});
		return true;
	case VariantType::TRANSFORM:
		visit(std::type_identity<Transform> {});
		return true;
	case VariantType::VERTEX:
		visit(std::type_identity<Vertex> {});
		return true;
	case VariantType::STRING:
		visit(std::type_identity<String> {});
		return true;
	default:
		return false;
	}
}

} // namespace

const ClassInfo* Variant::get_builtin_class_info(VariantType type) {
	const ClassInfo* info = nullptr;
	visit_builtin_type(type, [&]<class T>(std::type_identity<T>) {
		static const ClassInfo builtin = ClassInfo::create_from_type<T>();
		info = &builtin;
	});
	return info;
}

Variant Variant::from_value(const ClassInfo& info, const void* src) {
	Variant result;
	if (visit_builtin_type(
				info.variant_type,
				[&]<class T>(std::type_identity<T>) {
					result = src ? Variant(*static_cast<const T*>(src)) : Variant(T {});
				}
		))
	{
		return result;
	}
	if (info.variant_type != VariantType::VALUE || !(src ? info.can_copy() : info.can_create())) {
		return {};
	}
	result._data = ValueBox(info, src);
	result._type = VariantType::VALUE;
	return result;
}

Variant Variant::default_value(const ClassInfo& info) {
	return from_value(info, nullptr);
}

ObjectHandle::ObjectHandle(Reflected* object) : _object { object } {
	_owning = _object && _object->is_ref_counted() && static_cast<RefCounted*>(_object)->try_reference();
}

ObjectHandle::ObjectHandle(const ObjectHandle& other) noexcept : _object { other._object }, _owning { other._owning } {
	if (_owning)
		static_cast<RefCounted*>(_object)->reference();
}

void ObjectHandle::_release() noexcept {
	if (_owning)
		static_cast<RefCounted*>(_object)->unreference();
	_object = nullptr;
	_owning = false;
}

ObjectHandle& ObjectHandle::operator=(const ObjectHandle& other) {
	// Reference first, so assigning a handle its own object never drops the last count.
	ObjectHandle copy { other };
	std::swap(_object, copy._object);
	std::swap(_owning, copy._owning);
	return *this;
}

ObjectHandle& ObjectHandle::operator=(ObjectHandle&& other) noexcept {
	if (this != &other) {
		_release();
		_object = std::exchange(other._object, nullptr);
		_owning = std::exchange(other._owning, false);
	}
	return *this;
}

Reflected* Variant::_object() const {
	auto* object = std::get_if<ObjectHandle>(&_data);
	return object ? object->get() : nullptr;
}

bool Variant::operator==(const Variant& other) const {
	// Types must match
	if (_type != other._type) {
		return false;
	}

	// Use std::visit to compare the values
	return std::visit(
			[](const auto& lhs, const auto& rhs) -> bool {
				using LhsType = std::decay_t<decltype(lhs)>;
				using RhsType = std::decay_t<decltype(rhs)>;

				// If types don't match at compile time, return false
				if constexpr (!std::is_same_v<LhsType, RhsType>) {
					return false;
				}
				// monostate (NIL) is always equal
				else if constexpr (std::is_same_v<LhsType, std::monostate>) {
					return true;
				}
				// For all other types, use their operator==
				else {
					return lhs == rhs;
				}
			},
			_data,
			other._data
	);
}

std::string_view Variant::get_type_name(VariantType type) {
	switch (type) {
	case VariantType::NIL:
		return "Nil";
	case VariantType::BOOL:
		return "bool";
	case VariantType::INT:
		return "int";
	case VariantType::FLOAT:
		return "float";
	case VariantType::VECTOR3:
		return "Vector3";
	case VariantType::VECTOR2:
		return "Vector2";
	case VariantType::VERTEX:
		return "Vertex";
	case VariantType::COLOR:
		return "Color";
	case VariantType::VECTOR4:
		return "Vector4";
	case VariantType::QUATERNION:
		return "Quaternion";
	case VariantType::MATRIX:
		return "Matrix";
	case VariantType::TRANSFORM:
		return "Transform";
	case VariantType::RID:
		return "RID";
	case VariantType::STRING:
		return "String";
	case VariantType::ARRAY:
		return "Array";
	case VariantType::PATH:
		return "Path";
	case VariantType::BYTE_ARRAY:
		return "ByteArray";
	case VariantType::OBJECT:
		return "Object";
	case VariantType::VALUE:
		return "Value";
	case VariantType::CALLABLE:
		return "Callable";
	case VariantType::INVALID:
		break;
	}
	return "Invalid";
}

bool Variant::booleanize() const {
	return std::visit(
			[](const auto& value) -> bool {
				using T = std::decay_t<decltype(value)>;
				if constexpr (std::is_same_v<T, std::monostate>) {
					return false;
				}
				else if constexpr (std::is_same_v<T, bool>) {
					return value;
				}
				else if constexpr (std::is_arithmetic_v<T>) {
					return value != T {};
				}
				else if constexpr (
						std::is_same_v<T, String> || std::is_same_v<T, Path> || std::is_same_v<T, VariantArray> ||
						std::is_same_v<T, ByteArray>
				)
				{
					return !value.empty();
				}
				else if constexpr (std::is_same_v<T, ObjectHandle>) {
					return value.get() != nullptr;
				}
				else if constexpr (std::is_same_v<T, ValueBox>) {
					return true;
				}
				else if constexpr (std::is_same_v<T, RID>) {
					return value != RID {};
				}
				else if constexpr (std::is_same_v<T, Callable>) {
					return value.is_valid();
				}
				else {
					// Math values: anything but the default (zero vector, identity quaternion/matrix/transform).
					return !(value == T {});
				}
			},
			_data
	);
}

String Variant::to_string() const {
	switch (_type) {
	case VariantType::NIL:
		return "nil";
	case VariantType::BOOL:
		return std::get<bool>(_data) ? "true" : "false";
	case VariantType::INT:
		return String::format("{}", std::get<int64_t>(_data));
	case VariantType::FLOAT:
		return std::format("{:f}", std::get<real_t>(_data));
	case VariantType::STRING:
		return std::get<String>(_data);
	case VariantType::VECTOR2: {
		auto& v = std::get<Vector2>(_data);
		return std::format("({:f}, {:f})", v.x, v.y);
	}
	case VariantType::VECTOR3: {
		auto& v = std::get<Vector3>(_data);
		return std::format("({:f}, {:f}, {:f})", v.x, v.y, v.z);
	}
	case VariantType::COLOR: {
		auto& c = std::get<Color>(_data);
		return std::format("rgba({:f}, {:f}, {:f}, {:f})", c.r, c.g, c.b, c.a);
	}
	case VariantType::VECTOR4: {
		auto& v = std::get<Vector4>(_data);
		return std::format("({:f}, {:f}, {:f}, {:f})", v.x, v.y, v.z, v.w);
	}
	case VariantType::QUATERNION: {
		auto& q = std::get<Quaternion>(_data);
		return std::format("({:f}, {:f}, {:f}, {:f})", q.x, q.y, q.z, q.w);
	}
	case VariantType::MATRIX:
		return "[Matrix]";
	case VariantType::TRANSFORM:
		return "[Transform]";
	case VariantType::VERTEX:
		return "[Vertex]"; // expand if Vertex gains a meaningful string form
	case VariantType::PATH:
		return String(std::get<Path>(_data).string());
	case VariantType::RID:
		return String::format("RID({})", std::get<RID>(_data).id);
	case VariantType::ARRAY:
		return "[Array]";
	case VariantType::BYTE_ARRAY:
		return std::format("[ByteArray: {}]", std::get<ByteArray>(_data).size());
	case VariantType::OBJECT:
		return String::format("[Object] : {}", get_name());
	case VariantType::VALUE: {
		const ValueBox& box = std::get<ValueBox>(_data);
		return box.get_class_info() ? std::format("[{}]", box.get_class_info()->name.str()) : "[Value]";
	}
	case VariantType::CALLABLE:
		return "[Callable]";
	case VariantType::INVALID:
		return "[Invalid]";
	}
	return "[Unknown]";
}

String Variant::get_name() const {
	if (_type != VariantType::OBJECT) {
		return to_string();
	}
	Reflected* object = _object();
	return object ? String(object->get_class_name()) : String("[Object: null]");
}

namespace {

template <class T>
concept has_builtin_ftype = has_ftype<T>;

} // namespace

Variant::Instance Variant::get_instance() const {
	return std::visit(
			[](const auto& value) -> Instance {
				using T = std::decay_t<decltype(value)>;
				if constexpr (std::is_same_v<T, ObjectHandle>) {
					Reflected* object = value.get();
					return { object, object ? object->get_class_info() : nullptr };
				}
				else if constexpr (std::is_same_v<T, ValueBox>) {
					return { const_cast<void*>(value.get()), value.get() ? value.get_class_info() : nullptr };
				}
				else if constexpr (has_builtin_ftype<T>) {
					return { const_cast<T*>(&value), get_builtin_class_info(get_variant_type<T>()) };
				}
				else {
					return {};
				}
			},
			_data
	);
}

template <class TVisit>
bool Variant::_walk(TVisit&& visit) const {
	Instance instance = get_instance();
	return instance.info && instance.info->walk(instance.data, std::forward<TVisit>(visit));
}

Variant Variant::_get_property(std::string_view key, bool enforce_public) const {
	Variant result;
	_walk([&](const ClassInfo& info, void* object) {
		for (auto& property : info.properties) {
			if (property.name == key) {
				if (property.getter && (!enforce_public || property.getter_access == AccessLevel::Public)) {
					result = property.getter(object);
				}
				return true;
			}
		}
		return false;
	});
	return result;
}

bool Variant::_set_property(std::string_view key, const Variant& value, bool enforce_public) {
	bool applied = false;
	_walk([&](const ClassInfo& info, void* object) {
		for (auto& property : info.properties) {
			if (property.name == key) {
				if (property.setter && (!enforce_public || property.setter_access == AccessLevel::Public)) {
					applied = property.setter(object, value);
				}
				return true;
			}
		}
		return false;
	});
	return applied;
}

Variant Variant::get(std::string_view key) const {
	fassert(_is_reflectable(), "Variant has no properties or methods");
	return _get_property(key, true);
}

Variant Variant::get_internal(std::string_view key) const {
	fassert(_is_reflectable(), "Variant has no properties or methods");
	return _get_property(key, false);
}

bool Variant::set(std::string_view key, const Variant& value) {
	fassert(_is_reflectable(), "Variant has no properties or methods");
	return _set_property(key, value, true);
}

bool Variant::set_internal(std::string_view key, const Variant& value) {
	fassert(_is_reflectable(), "Variant has no properties or methods");
	return _set_property(key, value, false);
}

Variant Variant::call(std::string_view method_name) {
	return _internal_call(method_name, {}, true);
}

Variant Variant::call_internal(std::string_view method_name) {
	return _internal_call(method_name, {}, false);
}

Variant Variant::_internal_call(std::string_view method_name, std::span<Variant> args, bool enforce_public) {
	fassert(_is_reflectable(), "Variant has no properties or methods");
	Variant result;
	_walk([&](const ClassInfo& info, void* object) {
		for (const ClassInfo::Method& method : info.methods) {
			if (method.name == method_name) {
				if (!enforce_public || method.access == AccessLevel::Public) {
					result = method.call(object, args);
				}
				return true;
			}
		}
		return false;
	});
	return result;
}

std::vector<Variant> pad_with_defaults(std::span<Variant> args, std::span<const Variant> defaults, size_t param_count) {
	if (args.size() > param_count || args.size() + defaults.size() < param_count) {
		fassert(false,
				std::format(
						"Expected {} to {} arguments and got {}",
						param_count - std::min(defaults.size(), param_count),
						param_count,
						args.size()
				));
	}
	std::vector<Variant> padded;
	padded.reserve(param_count);
	padded.insert(padded.end(), args.begin(), args.end());
	for (size_t i = args.size(); i < param_count; ++i) {
		padded.push_back(defaults[i - (param_count - defaults.size())]);
	}
	return padded;
}

} //namespace feather
