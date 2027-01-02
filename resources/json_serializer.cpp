module;

#define SIMDJSON_EXCEPTIONS 0
#include <simdjson.h>
#include <nlohmann/json.hpp>

module feather.resources;

import std.compat;

namespace feather {

namespace {

constexpr int64_t scene_version = 1;
// Levels of nested objects and arrays. Reading and writing recurse, so this keeps them within the stack.
constexpr size_t max_depth = 256;

// Keeps keys in the order they are written, and prints a real_t as the shortest text that reads back the same.
using Json = nlohmann::basic_json<nlohmann::ordered_map, std::vector, std::string, bool, int64_t, uint64_t, real_t>;

// What a property holds, which decides how its value is read and written. INVALID means that nothing says, so the
// value must carry its own type.
struct ExpectedType {
	VariantType type = VariantType::INVALID;
	const EnumInfo* enum_info = nullptr;

	bool is_known() const { return type != VariantType::INVALID; }
};

// Types Variant stores itself that need their name written where nothing else says what a value is.
constexpr std::array named_types { VariantType::VECTOR2,	VariantType::VECTOR3, VariantType::VECTOR4,
								   VariantType::QUATERNION, VariantType::COLOR,	  VariantType::MATRIX,
								   VariantType::TRANSFORM,	VariantType::VERTEX,  VariantType::RID,
								   VariantType::BYTE_ARRAY, VariantType::OBJECT };

std::optional<VariantType> find_named_type(std::string_view name) {
	const auto it = std::ranges::find(named_types, name, &Variant::get_type_name);
	return it == named_types.end() ? std::nullopt : std::optional(*it);
}

// The class of a value type or math type with this name, or null. A Variant can only hold one that can be copied.
const ClassInfo* find_value_class(std::string_view name) {
	const ClassInfo* info = ClassDB::get_class_info(StaticString(name));
	if (const auto type = info ? std::nullopt : find_named_type(name))
		info = Variant::get_builtin_class_info(*type);
	return info && info->is_value_type && info->can_create() && info->can_copy() ? info : nullptr;
}

const ClassInfo::Property* find_property(const ClassInfo& class_info, std::string_view name) {
	for (const ClassInfo* info = &class_info; info; info = info->parent_info) {
		const auto it = std::ranges::find_if(info->properties, [name](const ClassInfo::Property& property) {
			return property.name == name;
		});
		if (it != info->properties.end())
			return &*it;
	}
	return nullptr;
}

// The number of floats in a type written as an array of them; 0 for any other type.
size_t get_float_count(VariantType type) {
	switch (type) {
	case VariantType::VECTOR2:
		return 2;
	case VariantType::VECTOR3:
		return 3;
	case VariantType::VECTOR4:
	case VariantType::QUATERNION:
	case VariantType::COLOR:
		return 4;
	case VariantType::MATRIX:
		return 16;
	default:
		return 0;
	}
}

// Appends the JSON with one member per line, but arrays of plain values on a single line.
// False when it is nested too deeply to be read back.
bool append_text(const Json& json, size_t depth, std::string& out) {
	if (!json.is_structured() || json.empty()) {
		out += json.dump();
		return true;
	}
	if (depth + 1 >= max_depth)
		return false;
	const bool is_single_line =
			json.is_array() && std::ranges::all_of(json, [](const Json& element) { return element.is_primitive(); });
	out += json.is_array() ? '[' : '{';
	bool is_first = true;
	for (const auto& [key, value] : json.items()) {
		if (!is_first)
			out += is_single_line ? ", " : ",";
		is_first = false;
		if (!is_single_line) {
			out += '\n';
			out.append(depth + 1, '\t');
		}
		if (json.is_object()) {
			out += Json(key).dump();
			out += ": ";
		}
		if (!append_text(value, depth + 1, out))
			return false;
	}
	if (!is_single_line) {
		out += '\n';
		out.append(depth, '\t');
	}
	out += json.is_array() ? ']' : '}';
	return true;
}

std::expected<String, String> to_text(const Json& json) {
	std::string text;
	if (!append_text(json, 0, text))
		return std::unexpected(String::format("it is nested more than {} levels deep", max_depth));
	text += '\n';
	return String(text);
}

const SceneEntity* find_repeated_name(const std::vector<SceneEntity>& siblings) {
	std::unordered_set<String> names;
	const auto it = std::ranges::find_if(siblings, [&names](const SceneEntity& entity) {
		return !entity.name.empty() && !names.insert(entity.name).second;
	});
	return it == siblings.end() ? nullptr : &*it;
}

class JsonWriter {
public:
	using Result = std::expected<Json, String>;

private:
	bool _can_embed;
	Json _resources = Json::array();
	std::unordered_map<const Resource*, size_t> _embedded;

	static Result _write_floats(std::initializer_list<real_t> values) {
		Json array = Json::array();
		for (real_t value : values) {
			if (!std::isfinite(value))
				return std::unexpected(String("JSON has no infinity or NaN"));
			array.push_back(value);
		}
		return array;
	}

	static Result _write_text(std::string_view text) {
		if (!simdjson::validate_utf8(text.data(), text.size()))
			return std::unexpected(String("the text isn't valid UTF-8"));
		return Json(std::string(text));
	}

	static Result _write_reference(const ResourceReference& reference) {
		auto path = _write_text(reference.path);
		if (!path)
			return path;
		Json json = Json::object();
		json["rid"] = static_cast<uint64_t>(reference.rid.id);
		json["path"] = std::move(*path);
		return json;
	}

	Result _write_properties(const SceneComponent& component, const ClassInfo& info) {
		Json json = Json::object();
		for (const auto& [name, property] : component.properties) {
			const ClassInfo::Property* declared = find_property(info, name);
			if (!declared)
				return std::unexpected(String::format("{} has no property '{}'", component.class_name, name));
			auto written = write(property, { declared->type, declared->enum_info });
			if (!written)
				return std::unexpected(String::format("{}.{}: {}", component.class_name, name, written.error()));
			json[name.to_std_string()] = std::move(*written);
		}
		return json;
	}

	// The class of the instance and what differs from a new one.
	Result _write_instance(const Variant& instance, const Variant& base) {
		const SceneComponent difference = SceneComponent::create_from_difference(instance, base);
		auto properties = _write_properties(difference, *instance.get_instance().info);
		if (!properties)
			return properties;
		Json json = Json::object();
		json["class"] = difference.class_name.to_std_string();
		if (!properties->empty())
			json["properties"] = std::move(*properties);
		return json;
	}

	Result _write_embedded(const Variant& value, const Resource& resource) {
		auto [it, is_new] = _embedded.try_emplace(&resource, _resources.size());
		const size_t index = it->second;
		if (is_new) {
			// The slot is taken first, because writing the properties can embed more resources.
			_resources.push_back(nullptr);
			// Never held by a Ref, so the registry doesn't announce it as a loaded resource.
			const auto base = ClassDB::create_object<Resource>(value.get_instance().info->name);
			if (!base)
				return std::unexpected(String::format("{} can't be created", value.get_instance().info->name));
			auto written = _write_instance(value, Variant(*base));
			if (!written)
				return written;
			_resources[index] = std::move(*written);
		}
		Json json = Json::object();
		json["embedded"] = index;
		return json;
	}

	Result _write_object(const Variant& value) {
		const auto object = value.as<Reflected*>();
		if (!object || !*object)
			return Json(nullptr);
		const auto resource = value.as<Resource*>();
		if (!resource)
			return std::unexpected(String::format("{} isn't a resource", (*object)->get_class_name()));

		const auto reference = ResourceReference::create_from_resource(**resource);
		if (reference)
			return _write_reference(*reference);
		// One that was loaded from a file has a path even when the file's RID has changed since.
		if (_can_embed && (*resource)->get_path().empty() &&
			(*resource)->get_class_info()->has_modifier("embeddable"_ss))
			return _write_embedded(value, **resource);
		return std::unexpected(
				String::format("the {} can't be saved: {}", (*resource)->get_class_name(), reference.error())
		);
	}

	Result _write_value(const Variant& value, const EnumInfo* enum_info) {
		switch (value.get_type()) {
		case VariantType::NIL:
			return Json(nullptr);
		case VariantType::BOOL:
			return Json(value.as<bool>().value());
		case VariantType::INT: {
			const int64_t number = value.as<int64_t>().value();
			// A combination of flags has no name and stays a number.
			if (const auto name = enum_info ? enum_info->name_of(number) : std::nullopt)
				return Json(std::string(*name));
			return Json(number);
		}
		case VariantType::FLOAT: {
			const real_t number = value.as<real_t>().value();
			if (!std::isfinite(number))
				return std::unexpected(String("JSON has no infinity or NaN"));
			return Json(number);
		}
		case VariantType::STRING:
			return _write_text(value.as<String>().value());
		case VariantType::VECTOR2: {
			const auto v = value.as<Vector2>().value();
			return _write_floats({ v.x, v.y });
		}
		case VariantType::VECTOR3: {
			const auto v = value.as<Vector3>().value();
			return _write_floats({ v.x, v.y, v.z });
		}
		case VariantType::VECTOR4: {
			const auto v = value.as<Vector4>().value();
			return _write_floats({ v.x, v.y, v.z, v.w });
		}
		case VariantType::QUATERNION: {
			const auto q = value.as<Quaternion>().value();
			return _write_floats({ q.x, q.y, q.z, q.w });
		}
		case VariantType::COLOR: {
			const auto c = value.as<Color>().value();
			return _write_floats({ c.r, c.g, c.b, c.a });
		}
		case VariantType::MATRIX: {
			const auto m = value.as<Matrix>().value();
			const auto& [x, y, z, w] = std::tie(m.x_axis, m.y_axis, m.z_axis, m.w_axis);
			return _write_floats({ x.x, x.y, x.z, x.w, y.x, y.y, y.z, y.w, z.x, z.y, z.z, z.w, w.x, w.y, w.z, w.w });
		}
		case VariantType::TRANSFORM:
		case VariantType::VERTEX: {
			const ClassInfo& info = *value.get_instance().info;
			const Variant base = Variant::default_value(info);
			return _write_properties(SceneComponent::create_from_difference(value, base), info);
		}
		case VariantType::RID:
			return Json(static_cast<uint64_t>(value.as<RID>().value().id));
		case VariantType::ARRAY: {
			Json array = Json::array();
			for (const Variant& element : value.as<VariantArray>().value()) {
				auto written = write(element, {});
				if (!written)
					return std::unexpected(String::format("[{}]: {}", array.size(), written.error()));
				array.push_back(std::move(*written));
			}
			return array;
		}
		case VariantType::BYTE_ARRAY: {
			Json array = Json::array();
			for (const Byte byte : value.as<ByteArray>().value())
				array.push_back(static_cast<int64_t>(byte));
			return array;
		}
		case VariantType::VALUE: {
			const ClassInfo& info = *value.get_instance().info;
			if (!info.can_create())
				return std::unexpected(String::format("{} can't be created", info.name));
			return _write_instance(value, Variant::default_value(info));
		}
		case VariantType::OBJECT:
			return _write_object(value);
		case VariantType::CALLABLE:
		case VariantType::INVALID:
			break;
		}
		return std::unexpected(
				String::format("{} values can't be written as JSON", Variant::get_type_name(value.get_type()))
		);
	}

	Result _write_components(const std::vector<SceneComponent>& components) {
		Json json = Json::object();
		for (const SceneComponent& component : components) {
			const ClassInfo* info = find_value_class(component.class_name);
			if (!info)
				return std::unexpected(String::format("{} isn't a value type", component.class_name));
			auto written = _write_properties(component, *info);
			if (!written)
				return written;
			json[component.class_name.to_std_string()] = std::move(*written);
		}
		return json;
	}

	Result _write_children(const std::vector<SceneEntity>& children) {
		if (const SceneEntity* repeated = find_repeated_name(children))
			return std::unexpected(String::format("two entities next to each other are named '{}'", repeated->name));
		Json array = Json::array();
		for (const SceneEntity& child : children) {
			auto written = _write_entity(child);
			if (!written)
				return std::unexpected(String::format("{}/{}", child.name, written.error()));
			array.push_back(std::move(*written));
		}
		return array;
	}

	Result _write_entity(const SceneEntity& entity) {
		Json json = Json::object();
		if (!entity.name.empty()) {
			if (entity.name.view().contains('\0'))
				return std::unexpected(String("an entity's name can't contain a null character"));
			auto name = _write_text(entity.name);
			if (!name)
				return name;
			json["name"] = std::move(*name);
		}
		if (entity.scene.is_valid()) {
			if (!entity.children.empty())
				return std::unexpected(String("the children of a scene come from its file"));
			if (!entity.scene.path.empty() && !FileSystem::get()->is_within_project(entity.scene.path))
				return std::unexpected(
						String::format(
								"the scene '{}' is outside the project, so its RID is never saved", entity.scene.path
						)
				);
			auto reference = _write_reference(entity.scene);
			if (!reference)
				return reference;
			json["scene"] = std::move(*reference);
		}
		if (!entity.components.empty()) {
			auto components = _write_components(entity.components);
			if (!components)
				return components;
			json["components"] = std::move(*components);
		}
		if (!entity.children.empty()) {
			auto children = _write_children(entity.children);
			if (!children)
				return children;
			json["children"] = std::move(*children);
		}
		return json;
	}

public:
	explicit JsonWriter(bool can_embed) : _can_embed { can_embed } {}

	Result write(const Variant& value, ExpectedType expected) {
		auto written = _write_value(value, expected.enum_info);
		if (!written || expected.is_known())
			return written;
		const VariantType type = value.get_type();
		// A reference shows what it is, but null alone would be read as no value rather than no object.
		const bool needs_type =
				type == VariantType::OBJECT ? written->is_null() : std::ranges::contains(named_types, type);
		if (!needs_type)
			return written;
		Json json = Json::object();
		json["type"] = std::string(Variant::get_type_name(type));
		json["value"] = std::move(*written);
		return json;
	}

	Result write_scene(const SceneEntity& root) {
		if (root.scene.is_valid())
			return std::unexpected(String("a scene can't be an instance itself"));
		auto entity = _write_entity(root);
		if (!entity)
			return entity;
		Json json = Json::object();
		json["version"] = scene_version;
		for (const char* key : { "name", "components" }) {
			if (auto it = entity->find(key); it != entity->end())
				json[key] = std::move(*it);
		}
		if (!_resources.empty())
			json["resources"] = std::move(_resources);
		auto children = entity->find("children");
		json["entities"] = children == entity->end() ? Json::array() : std::move(*children);
		return json;
	}
};

class JsonReader {
	using Element = simdjson::dom::element;
	using Object = simdjson::dom::object;
	using Array = simdjson::dom::array;
	template <class T>
	using Result = std::expected<T, String>;

	std::string_view _source_name;
	std::vector<Ref<Resource>> _resources;

	void _warn(std::string_view message) const { std::println(std::cerr, "warning: {}: {}", _source_name, message); }

	static std::unexpected<String> _create_error(std::string_view message) { return std::unexpected(String(message)); }

	static std::optional<Element> _find(Object object, std::string_view key) {
		Element element;
		if (object.at_key(key).get(element))
			return std::nullopt;
		return element;
	}

	static Result<real_t> _read_float(Element element) {
		double number = 0;
		if (element.get(number))
			return _create_error("expected a number");
		const real_t value = static_cast<real_t>(number);
		if (!std::isfinite(value))
			return _create_error("the number is too large");
		return value;
	}

	static Result<Variant> _read_floats(Element element, VariantType type) {
		const size_t count = get_float_count(type);
		Array array;
		if (element.get(array) || array.size() != count)
			return _create_error(std::format("expected an array of {} numbers", count));
		std::array<real_t, 16> f {};
		size_t index = 0;
		for (Element component : array) {
			const auto value = _read_float(component);
			if (!value)
				return std::unexpected(value.error());
			f[index++] = *value;
		}
		switch (type) {
		case VariantType::VECTOR2:
			return Variant(Vector2(f[0], f[1]));
		case VariantType::VECTOR3:
			return Variant(Vector3(f[0], f[1], f[2]));
		case VariantType::VECTOR4:
			return Variant(Vector4(f[0], f[1], f[2], f[3]));
		case VariantType::QUATERNION:
			return Variant(Quaternion(f[0], f[1], f[2], f[3]));
		case VariantType::COLOR:
			return Variant(Color(f[0], f[1], f[2], f[3]));
		default:
			return Variant(
					Matrix(Vector4(f[0], f[1], f[2], f[3]),
						   Vector4(f[4], f[5], f[6], f[7]),
						   Vector4(f[8], f[9], f[10], f[11]),
						   Vector4(f[12], f[13], f[14], f[15]))
			);
		}
	}

	static Result<ResourceReference> _read_reference(Object object) {
		ResourceReference reference;
		uint64_t rid = 0;
		const auto rid_element = _find(object, "rid");
		if (!rid_element || rid_element->get(rid) || rid == 0)
			return _create_error("a reference needs a \"rid\" above 0");
		reference.rid = RID { static_cast<size_t>(rid) };
		if (const auto path_element = _find(object, "path")) {
			std::string_view path;
			if (path_element->get(path))
				return _create_error("\"path\" must be text");
			reference.path = path;
		}
		return reference;
	}

	Result<Variant> _read_resource(Element element) const {
		if (element.is_null())
			return Variant(Ref<Resource>());
		Object object;
		if (element.get(object))
			return _create_error("expected a resource or null");
		if (const auto index_element = _find(object, "embedded")) {
			uint64_t index = 0;
			if (index_element->get(index) || index >= _resources.size())
				return _create_error("\"embedded\" isn't an index into \"resources\"");
			return Variant(_resources[index]);
		}
		const auto reference = _read_reference(object);
		if (!reference)
			return std::unexpected(reference.error());
		return Variant(reference->load());
	}

	Result<Variant> _read_known(Element element, ExpectedType expected) const {
		switch (expected.type) {
		case VariantType::BOOL: {
			bool value = false;
			if (element.get(value))
				return _create_error("expected true or false");
			return Variant(value);
		}
		case VariantType::INT: {
			std::string_view name;
			if (expected.enum_info && !element.get(name)) {
				const auto value = expected.enum_info->value_of(name);
				if (!value)
					return _create_error(std::format("{} has no value '{}'", expected.enum_info->name, name));
				return Variant(*value);
			}
			int64_t value = 0;
			if (element.get(value))
				return _create_error("expected an integer");
			return Variant(value);
		}
		case VariantType::FLOAT: {
			const auto value = _read_float(element);
			if (!value)
				return std::unexpected(value.error());
			return Variant(*value);
		}
		case VariantType::STRING: {
			std::string_view value;
			if (element.get(value))
				return _create_error("expected text");
			return Variant(String(value));
		}
		case VariantType::VECTOR2:
		case VariantType::VECTOR3:
		case VariantType::VECTOR4:
		case VariantType::QUATERNION:
		case VariantType::COLOR:
		case VariantType::MATRIX:
			return _read_floats(element, expected.type);
		case VariantType::TRANSFORM:
		case VariantType::VERTEX: {
			Variant value = Variant::default_value(*Variant::get_builtin_class_info(expected.type));
			if (auto done = _read_into(element, value); !done)
				return std::unexpected(done.error());
			return value;
		}
		case VariantType::RID: {
			uint64_t value = 0;
			if (element.get(value))
				return _create_error("expected a RID");
			return Variant(RID { static_cast<size_t>(value) });
		}
		case VariantType::ARRAY: {
			Array array;
			if (element.get(array))
				return _create_error("expected an array");
			VariantArray values;
			for (Element child : array) {
				auto value = read(child, {});
				if (!value)
					return std::unexpected(String::format("[{}]: {}", values.size(), value.error()));
				values.push_back(std::move(*value));
			}
			return Variant(std::move(values));
		}
		case VariantType::BYTE_ARRAY: {
			Array array;
			if (element.get(array))
				return _create_error("expected an array of bytes");
			ByteArray bytes;
			for (Element child : array) {
				uint64_t byte = 0;
				if (child.get(byte) || byte > 255)
					return _create_error("expected an array of bytes");
				bytes.push_back(static_cast<Byte>(byte));
			}
			return Variant(std::move(bytes));
		}
		case VariantType::OBJECT:
			return _read_resource(element);
		case VariantType::VALUE:
			return _read_value(element);
		default:
			return _create_error(std::format("{} values can't be read", Variant::get_type_name(expected.type)));
		}
	}

	// A value type with its class, as JsonWriter writes one.
	Result<Variant> _read_value(Element element) const {
		Object object;
		std::string_view class_name;
		if (element.get(object) || object.at_key("class").get(class_name))
			return _create_error("expected an object with a \"class\"");
		const ClassInfo* info = find_value_class(class_name);
		if (!info)
			return _create_error(std::format("'{}' isn't a value type", class_name));
		Variant value = Variant::default_value(*info);
		if (const auto properties = _find(object, "properties")) {
			if (auto done = _read_into(*properties, value); !done)
				return std::unexpected(done.error());
		}
		return value;
	}

	// A property that can't be read keeps its default, so one outdated value doesn't make a whole file unreadable.
	Result<SceneComponent> _read_component(Element element, const ClassInfo& info) const {
		Object object;
		if (element.get(object))
			return _create_error(std::format("{}: expected an object", info.name));
		SceneComponent component { .class_name = info.name };
		for (const auto& [name, property] : object) {
			const ClassInfo::Property* declared = find_property(info, name);
			if (!declared) {
				_warn(std::format("{} has no property '{}', skipping it", info.name, name));
				continue;
			}
			auto value = read(property, { declared->type, declared->enum_info });
			if (!value) {
				_warn(std::format("{}.{}: {}, skipping it", info.name, name, value.error()));
				continue;
			}
			if (declared->type == VariantType::OBJECT && !property.is_null() && !static_cast<Reflected*>(*value))
				_warn(std::format("{}.{} is left empty, because its resource can't be loaded", info.name, name));
			component.properties.emplace_back(name, std::move(*value));
		}
		return component;
	}

	// Sets the properties listed in `element` on `instance`.
	Result<void> _read_into(Element element, Variant& instance) const {
		const auto component = _read_component(element, *instance.get_instance().info);
		if (!component)
			return std::unexpected(component.error());
		for (const String& name : component->apply_to(instance))
			_warn(std::format("{}.{} doesn't accept its saved value, skipping it", component->class_name, name));
		return {};
	}

	Result<void> _read_resources(Element element) {
		Array array;
		if (element.get(array))
			return _create_error("\"resources\" must be an array");
		// Every resource exists before any property is read, so one can refer to another wherever it is listed.
		for (Element entry : array) {
			Object object;
			std::string_view class_name;
			if (entry.get(object) || object.at_key("class").get(class_name))
				return _create_error(std::format("resources[{}] needs a \"class\"", _resources.size()));
			const ClassInfo* info = ClassDB::get_class_info(StaticString(class_name));
			Ref<Resource> resource;
			if (info && info->has_modifier("embeddable"_ss))
				resource = Ref<Resource>(ClassDB::create_object<Resource>(info->name).release());
			if (!resource)
				_warn(std::format("resources[{}]: '{}' isn't an embeddable class", _resources.size(), class_name));
			_resources.push_back(std::move(resource));
		}
		size_t index = 0;
		for (Element entry : array) {
			const Ref<Resource>& resource = _resources[index];
			Element properties;
			if (resource && !entry.at_key("properties").get(properties)) {
				Variant instance(resource);
				if (auto done = _read_into(properties, instance); !done)
					return std::unexpected(String::format("resources[{}]: {}", index, done.error()));
			}
			++index;
		}
		return {};
	}

	Result<std::vector<SceneEntity>> _read_children(Element element) const {
		Array array;
		if (element.get(array))
			return _create_error("expected an array of entities");
		std::vector<SceneEntity> children;
		for (Element entry : array) {
			auto child = _read_entity(entry);
			if (!child)
				return std::unexpected(String::format("[{}]: {}", children.size(), child.error()));
			children.push_back(std::move(*child));
		}
		if (const SceneEntity* repeated = find_repeated_name(children))
			return _create_error(std::format("two entities next to each other are named '{}'", repeated->name));
		return children;
	}

	Result<SceneEntity> _read_entity(Element element) const {
		Object object;
		if (element.get(object))
			return _create_error("expected an object");
		SceneEntity entity;
		if (const auto name_element = _find(object, "name")) {
			std::string_view name;
			if (name_element->get(name))
				return _create_error("\"name\" must be text");
			if (name.contains('\0'))
				return _create_error("an entity's name can't contain a null character");
			entity.name = name;
		}
		if (const auto scene = _find(object, "scene")) {
			Object reference_object;
			if (scene->get(reference_object))
				return _create_error("\"scene\" must be an object");
			auto reference = _read_reference(reference_object);
			if (!reference)
				return std::unexpected(String::format("{}: {}", entity.name, reference.error()));
			entity.scene = std::move(*reference);
		}
		if (const auto components = _find(object, "components")) {
			Object components_object;
			if (components->get(components_object))
				return _create_error(std::format("{}: \"components\" must be an object", entity.name));
			for (const auto& [class_name, value] : components_object) {
				const ClassInfo* info = find_value_class(class_name);
				if (!info) {
					_warn(std::format("{}: no component is named '{}', skipping it", entity.name, class_name));
					continue;
				}
				auto component = _read_component(value, *info);
				if (!component)
					return std::unexpected(String::format("{}: {}", entity.name, component.error()));
				entity.components.push_back(std::move(*component));
			}
		}
		if (const auto children_element = _find(object, "children")) {
			if (entity.scene.is_valid())
				return _create_error(std::format("{}: the children of a scene come from its file", entity.name));
			auto children = _read_children(*children_element);
			if (!children)
				return std::unexpected(String::format("{}/{}", entity.name, children.error()));
			entity.children = std::move(*children);
		}
		return entity;
	}

public:
	explicit JsonReader(std::string_view source_name) : _source_name { source_name } {}

	Result<Variant> read(Element element, ExpectedType expected) const {
		if (expected.is_known())
			return _read_known(element, expected);
		switch (element.type()) {
		case simdjson::dom::element_type::NULL_VALUE:
			return Variant();
		case simdjson::dom::element_type::BOOL:
			return _read_known(element, { VariantType::BOOL });
		case simdjson::dom::element_type::INT64:
			return _read_known(element, { VariantType::INT });
		case simdjson::dom::element_type::DOUBLE:
			return _read_known(element, { VariantType::FLOAT });
		case simdjson::dom::element_type::STRING:
			return _read_known(element, { VariantType::STRING });
		case simdjson::dom::element_type::ARRAY:
			return _read_known(element, { VariantType::ARRAY });
		case simdjson::dom::element_type::OBJECT:
			break;
		default:
			return _create_error("the number doesn't fit in 64 bits");
		}

		Object object;
		if (element.get(object))
			return _create_error("expected an object");
		if (_find(object, "class"))
			return _read_value(element);
		std::string_view type_name;
		if (object.at_key("type").get(type_name))
			return _read_resource(element);
		const auto value = _find(object, "value");
		if (!value)
			return _create_error(std::format("'{}' has no \"value\"", type_name));
		if (const auto type = find_named_type(type_name))
			return _read_known(*value, { *type });
		return _create_error(std::format("'{}' isn't a type", type_name));
	}

	Result<SceneEntity> read_scene(Element element) {
		Object object;
		if (element.get(object))
			return _create_error("a scene must be an object");
		int64_t version = 0;
		if (object.at_key("version").get(version) || version < 1)
			return _create_error("a scene needs a \"version\"");
		if (version > scene_version)
			return _create_error(
					std::format("version {} is newer than the {} this engine reads", version, scene_version)
			);
		if (const auto resources = _find(object, "resources")) {
			if (auto done = _read_resources(*resources); !done)
				return std::unexpected(done.error());
		}
		auto root = _read_entity(element);
		if (!root)
			return root;
		if (root->scene.is_valid() || !root->children.empty())
			return _create_error("a scene lists its entities in \"entities\" and can't be an instance itself");
		if (const auto entities = _find(object, "entities")) {
			auto children = _read_children(*entities);
			if (!children)
				return std::unexpected(String::format("entities{}", children.error()));
			root->children = std::move(*children);
		}
		return root;
	}
};

// Parses `text` and passes its root to `read`, which must not keep it: the parser owns what it points to.
template <class T, class TRead>
std::expected<T, String> read_document(std::string_view text, std::string_view source_name, TRead&& read) {
	simdjson::dom::parser parser;
	simdjson::dom::element document;
	const simdjson::padded_string padded(text);
	if (const auto error = parser.allocate(padded.size(), max_depth))
		return std::unexpected(String::format("{}: {}", source_name, simdjson::error_message(error)));
	if (const auto error = parser.parse(padded).get(document))
		return std::unexpected(String::format("{}: {}", source_name, simdjson::error_message(error)));
	std::expected<T, String> result = read(document);
	if (!result)
		return std::unexpected(String::format("{}: {}", source_name, result.error()));
	return result;
}

} // namespace

std::expected<String, String> JsonSerializer::serialize(const Variant& value) {
	return JsonWriter(false).write(value, {}).and_then(to_text);
}

std::expected<Variant, String> JsonSerializer::parse(std::string_view text, std::string_view source_name) {
	return read_document<Variant>(text, source_name, [source_name](simdjson::dom::element document) {
		return JsonReader(source_name).read(document, {});
	});
}

std::expected<String, String> JsonSerializer::serialize_scene(const SceneEntity& root) {
	return JsonWriter(true).write_scene(root).and_then(to_text);
}

std::expected<SceneEntity, String> JsonSerializer::parse_scene(std::string_view text, std::string_view source_name) {
	return read_document<SceneEntity>(text, source_name, [source_name](simdjson::dom::element document) {
		return JsonReader(source_name).read_scene(document);
	});
}

} // namespace feather
