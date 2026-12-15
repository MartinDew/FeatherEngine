module;

#include <framework/singleton_helpers.h>

module feather.core;

import std;

namespace feather {

std::string_view SettingInfo::get_category() const {
	const std::size_t slash = name.view().find('/');
	return slash == String::npos ? std::string_view {} : name.view().substr(0, slash);
}

std::string_view SettingInfo::get_key() const {
	const std::size_t slash = name.view().find('/');
	return slash == String::npos ? name.view() : name.view().substr(slash + 1);
}

// Parses `text` as a BOOL (true/false/1/0/on/off/yes/no), INT, FLOAT, STRING or PATH; other types are an error.
static std::expected<Variant, String> _setting_string_to_variant(VariantType type, std::string_view text) {
	const auto parse_number = [text]<class T>(T& out) -> bool {
		const char* end = text.data() + text.size();
		auto [ptr, ec] = std::from_chars(text.data(), end, out);
		return ec == std::errc {} && ptr == end;
	};

	switch (type) {
	case VariantType::BOOL: {
		const String lower = String(text).to_lower();
		if (lower == "true" || lower == "1" || lower == "on" || lower == "yes")
			return Variant(true);
		if (lower == "false" || lower == "0" || lower == "off" || lower == "no")
			return Variant(false);
		break;
	}
	case VariantType::INT: {
		int64_t value = 0;
		if (parse_number(value))
			return Variant(value);
		break;
	}
	case VariantType::FLOAT: {
		real_t value = 0;
		if (parse_number(value))
			return Variant(value);
		break;
	}
	case VariantType::STRING:
		return Variant(String(text));
	case VariantType::PATH:
		return Variant(Path(text));
	default:
		return std::unexpected(std::format("{} values can't be parsed from text", Variant::get_type_name(type)));
	}

	return std::unexpected(std::format("'{}' is not a valid {}", text, Variant::get_type_name(type)));
}

// Brings `value` to the setting's type: text is parsed, an INT widens to FLOAT and a numeric array becomes a vector.
static std::expected<Variant, String> _coerce_to_setting_type(VariantType type, const Variant& value) {
	if (value.get_type() == type)
		return value;

	switch (value.get_type()) {
	case VariantType::STRING:
		return _setting_string_to_variant(type, value.as<String>().value());
	case VariantType::INT:
		if (type == VariantType::FLOAT)
			return Variant(static_cast<real_t>(value.as<int64_t>().value()));
		break;
	case VariantType::ARRAY: {
		const bool is_vector_like = type == VariantType::VECTOR2 || type == VariantType::VECTOR3 ||
				type == VariantType::VECTOR4 || type == VariantType::QUATERNION || type == VariantType::COLOR;
		if (!is_vector_like)
			break;

		std::vector<real_t> v;
		for (const Variant& element : value.as<VariantArray>().value()) {
			if (element.is_type(VariantType::FLOAT))
				v.push_back(element.as<real_t>().value());
			else if (element.is_type(VariantType::INT))
				v.push_back(static_cast<real_t>(element.as<int64_t>().value()));
			else
				return std::unexpected("array elements must be numbers");
		}
		if (type == VariantType::VECTOR2 && v.size() == 2)
			return Variant(Vector2 { v[0], v[1] });
		if (type == VariantType::VECTOR3 && v.size() == 3)
			return Variant(Vector3 { v[0], v[1], v[2] });
		if (type == VariantType::VECTOR4 && v.size() == 4)
			return Variant(Vector4 { v[0], v[1], v[2], v[3] });
		if (type == VariantType::QUATERNION && v.size() == 4)
			return Variant(Quaternion { v[0], v[1], v[2], v[3] });
		if (type == VariantType::COLOR && (v.size() == 3 || v.size() == 4))
			return Variant(Color { v[0], v[1], v[2], v.size() == 4 ? v[3] : real_t(1) });
		break;
	}
	default:
		break;
	}

	return std::unexpected(
			std::format(
					"expects a {}, got a {}", Variant::get_type_name(type), Variant::get_type_name(value.get_type())
			)
	);
}

FSINGLETON_INSTANCE(EngineSettings);

EngineSettings::EngineSettings() {
	FSINGLETON_CONSTRUCT_INSTANCE()

	for (const StaticString& name : ClassDB::get_class_names())
		_register_class_settings(name.str());
	_class_hook = ClassDB::on_class_registered(&EngineSettings::_register_class_settings);
}

EngineSettings::~EngineSettings() {
	ClassDB::unregister_class_delegate(_class_hook);
	_instance = nullptr;
}

void EngineSettings::_register_class_settings(std::string_view class_name) {
	const ClassInfo* info = ClassDB::get_class_info(StaticString(class_name));
	if (!info)
		return;
	for (const ClassInfo::Method& method : info->methods) {
		if (method.is_static && method.name == "_register_settings")
			method.call(nullptr, {});
	}
}

std::expected<void, String> EngineSettings::_validate(const SettingInfo& info, const Variant& value) {
	if (value.get_type() != info.get_type()) {
		return std::unexpected(
				std::format(
						"Setting '{}' expects a {}, got a {}",
						info.name,
						Variant::get_type_name(info.get_type()),
						Variant::get_type_name(value.get_type())
				)
		);
	}

	// The default stays valid even when it's outside the list, e.g. an empty "pick automatically".
	if (!info.get_allowed_values || value == info.default_value)
		return {};

	const std::vector<String> allowed = info.get_allowed_values();
	if (std::ranges::contains(allowed, value.to_string()))
		return {};

	String list;
	for (const String& option : allowed) {
		if (!list.empty())
			list += ", ";
		list += option;
	}
	return std::unexpected(
			std::format("'{}' is not a valid value for '{}' (expected one of: {})", value.to_string(), info.name, list)
	);
}

SettingSource EngineSettings::_get_current_source(const Entry& entry) {
	for (std::size_t i = source_count; i-- > 0;) {
		if (entry.layers[i])
			return static_cast<SettingSource>(i);
	}
	std::unreachable();
}

std::expected<void, String> EngineSettings::_check_source(const SettingInfo& info, SettingSource source) {
	if (source == SettingSource::Default)
		return std::unexpected("The default value can't be changed");

	if (source == SettingSource::User && !info.user_scope)
		return std::unexpected(std::format("Setting '{}' can't be set by the player", info.name));
	return {};
}

std::expected<void, String>
EngineSettings::_write_setting(std::string_view name, const std::optional<Variant>& input, SettingSource source) {
	std::vector<ChangedCallback> to_notify;
	Variant new_value;
	{
		std::unique_lock lock(_mutex);
		auto it = _settings.find(name);
		if (it == _settings.end()) {
			if (!input || source == SettingSource::Default)
				return std::unexpected(std::format("No setting named '{}'", name));
			_pending[String(name)][std::to_underlying(source)] = *input;
			return {};
		}

		Entry& entry = it->second;
		if (auto allowed = _check_source(entry.info, source); !allowed)
			return allowed;

		std::optional<Variant> value;
		if (input) {
			auto coerced = _coerce_to_setting_type(entry.info.get_type(), *input);
			if (!coerced)
				return std::unexpected(std::format("Setting '{}' {}", name, coerced.error()));
			if (auto valid = _validate(entry.info, *coerced); !valid)
				return valid;
			value = std::move(*coerced);
		}

		std::optional<Variant>& layer = entry.layers[std::to_underlying(source)];
		if (layer == value)
			return {};

		const Variant old_value = _get_current_value(entry);
		layer = std::move(value);
		new_value = _get_current_value(entry);
		if (old_value == new_value)
			return {};

		for (const auto& [id, callback] : entry.callbacks)
			to_notify.push_back(callback);
	}

	for (const ChangedCallback& callback : to_notify)
		callback(new_value);
	return {};
}

void EngineSettings::register_setting(SettingInfo info) {
	fassert(!info.default_value.is_nil(), std::format("Setting '{}' needs a default value", info.name));

	const String name = info.name;
	std::array<std::optional<Variant>, source_count> pending;
	{
		std::unique_lock lock(_mutex);
		fassert(!_settings.contains(name), std::format("Setting '{}' is already registered", name));

		if (auto it = _pending.find(name); it != _pending.end()) {
			pending = std::move(it->second);
			_pending.erase(it);
		}

		Entry entry { std::move(info), {}, {} };
		entry.layers[std::to_underlying(SettingSource::Default)] = entry.info.default_value;
		_settings.emplace(name, std::move(entry));
	}

	for (std::size_t i = 0; i < source_count; ++i) {
		if (!pending[i])
			continue;
		const auto source = static_cast<SettingSource>(i);
		if (auto applied = set_setting(name, *pending[i], source); !applied)
			std::println(
					std::cerr, "Ignoring {} override for '{}': {}", get_source_name(source), name, applied.error()
			);
	}
}

void EngineSettings::unregister_setting(std::string_view name) {
	std::unique_lock lock(_mutex);
	if (auto it = _settings.find(name); it != _settings.end())
		_settings.erase(it);
}

bool EngineSettings::has_setting(std::string_view name) const {
	std::shared_lock lock(_mutex);
	return _settings.contains(name);
}

std::vector<String> EngineSettings::get_setting_names() const {
	std::shared_lock lock(_mutex);
	std::vector<String> names;
	names.reserve(_settings.size());
	for (const auto& [name, entry] : _settings)
		names.push_back(name);
	return names;
}

std::optional<SettingInfo> EngineSettings::get_setting_info(std::string_view name) const {
	std::shared_lock lock(_mutex);
	auto it = _settings.find(name);
	if (it == _settings.end())
		return std::nullopt;
	return it->second.info;
}

Variant EngineSettings::get_setting(std::string_view name) const {
	std::shared_lock lock(_mutex);
	auto it = _settings.find(name);
	fassert(it != _settings.end(), std::format("No setting named '{}'", name));
	return _get_current_value(it->second);
}

SettingSource EngineSettings::get_setting_source(std::string_view name) const {
	std::shared_lock lock(_mutex);
	auto it = _settings.find(name);
	fassert(it != _settings.end(), std::format("No setting named '{}'", name));
	return _get_current_source(it->second);
}

std::expected<void, String>
EngineSettings::set_setting(std::string_view name, const Variant& value, SettingSource source) {
	return _write_setting(name, value, source);
}

std::expected<void, String>
EngineSettings::set_setting_from_string(std::string_view name, std::string_view text, SettingSource source) {
	return _write_setting(name, Variant(String(text)), source);
}

std::expected<void, String> EngineSettings::clear_setting(std::string_view name, SettingSource source) {
	return _write_setting(name, std::nullopt, source);
}

std::vector<std::pair<String, SettingSource>> EngineSettings::get_unconsumed_overrides() const {
	std::shared_lock lock(_mutex);
	std::vector<std::pair<String, SettingSource>> overrides;
	for (const auto& [name, layers] : _pending) {
		// A player's value for a setting nothing registered is left alone: its extension may just not be loaded.
		for (std::size_t i = std::to_underlying(SettingSource::Project); i < source_count; ++i) {
			if (layers[i] && i != std::to_underlying(SettingSource::User))
				overrides.emplace_back(name, static_cast<SettingSource>(i));
		}
	}
	return overrides;
}

std::vector<std::pair<String, Variant>>
EngineSettings::get_layer_values(SettingSource source, std::optional<SettingScope> scope) const {
	std::shared_lock lock(_mutex);
	std::vector<std::pair<String, Variant>> values;
	for (const auto& [name, entry] : _settings) {
		const std::optional<Variant>& value = entry.layers[std::to_underlying(source)];
		if (value && (!scope || entry.info.user_scope == scope))
			values.emplace_back(name, *value);
	}
	return values;
}

std::size_t EngineSettings::connect_changed(std::string_view name, ChangedCallback callback) {
	std::unique_lock lock(_mutex);
	auto it = _settings.find(name);
	fassert(it != _settings.end(), std::format("No setting named '{}'", name));

	const std::size_t id = _next_callback_id++;
	it->second.callbacks.emplace_back(id, std::move(callback));
	return id;
}

void EngineSettings::disconnect_changed(std::string_view name, std::size_t id) {
	std::unique_lock lock(_mutex);
	auto it = _settings.find(name);
	if (it == _settings.end())
		return;
	std::erase_if(it->second.callbacks, [id](const auto& entry) { return entry.first == id; });
}

} //namespace feather
