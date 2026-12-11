module;

#include <framework/singleton_helpers.h>

module feather.core;

import std;

namespace feather {

std::string_view SettingInfo::get_category() const {
	const std::size_t slash = name.find('/');
	return slash == std::string::npos ? std::string_view {} : std::string_view(name).substr(0, slash);
}

std::string_view SettingInfo::get_key() const {
	const std::size_t slash = name.find('/');
	return slash == std::string::npos ? std::string_view(name) : std::string_view(name).substr(slash + 1);
}

// Parses `text` as a BOOL (true/false/1/0/on/off/yes/no), INT, FLOAT, STRING or PATH; other types are an error.
static std::expected<Variant, std::string> _setting_string_to_variant(VariantType type, std::string_view text) {
	const auto parse_number = [text]<class T>(T& out) -> bool {
		const char* end = text.data() + text.size();
		auto [ptr, ec] = std::from_chars(text.data(), end, out);
		return ec == std::errc {} && ptr == end;
	};

	switch (type) {
	case VariantType::BOOL: {
		std::string lower(text);
		std::ranges::transform(lower, lower.begin(), [](unsigned char c) { return std::tolower(c); });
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
		return Variant(std::string(text));
	case VariantType::PATH:
		return Variant(Path(text));
	default:
		return std::unexpected(std::format("{} values can't be parsed from text", Variant::get_type_name(type)));
	}

	return std::unexpected(std::format("'{}' is not a valid {}", text, Variant::get_type_name(type)));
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
			method.invoke(nullptr, {});
	}
}

std::expected<void, std::string> EngineSettings::_validate(const SettingInfo& info, const Variant& value) {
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

	const std::vector<std::string> allowed = info.get_allowed_values();
	if (std::ranges::contains(allowed, value.to_string()))
		return {};

	std::string list;
	for (const std::string& option : allowed)
		list += list.empty() ? option : ", " + option;
	return std::unexpected(
			std::format("'{}' is not a valid value for '{}' (expected one of: {})", value.to_string(), info.name, list)
	);
}

const Variant& EngineSettings::_get_effective_value(const Entry& entry) {
	for (std::size_t i = source_count; i-- > 0;) {
		if (entry.layers[i])
			return *entry.layers[i];
	}
	std::unreachable();
}

SettingSource EngineSettings::_get_effective_source(const Entry& entry) {
	for (std::size_t i = source_count; i-- > 0;) {
		if (entry.layers[i])
			return static_cast<SettingSource>(i);
	}
	std::unreachable();
}

SettingSource EngineSettings::_get_source_for_scope(SettingScope scope) {
	return scope == SettingScope::Machine ? SettingSource::UserMachine : SettingSource::UserRoaming;
}

std::expected<void, std::string> EngineSettings::_check_source(const SettingInfo& info, SettingSource source) {
	if (source == SettingSource::Default)
		return std::unexpected("The default value can't be changed");

	const bool is_user = source == SettingSource::UserMachine || source == SettingSource::UserRoaming;
	if (is_user && (!info.user_scope || _get_source_for_scope(*info.user_scope) != source)) {
		return std::unexpected(
				std::format("Setting '{}' can't be set in the {} layer", info.name, get_source_name(source))
		);
	}
	return {};
}

std::expected<SettingSource, std::string> EngineSettings::_get_user_source(std::string_view name) const {
	std::shared_lock lock(_mutex);
	auto it = _settings.find(name);
	if (it == _settings.end())
		return std::unexpected(std::format("No setting named '{}'", name));
	if (!it->second.info.user_scope)
		return std::unexpected(std::format("Setting '{}' can't be set by the player", name));
	return _get_source_for_scope(*it->second.info.user_scope);
}

std::expected<void, std::string>
EngineSettings::_write_setting(std::string_view name, const std::optional<Variant>& value, SettingSource source) {
	std::vector<ChangedCallback> to_notify;
	Variant effective;
	bool restart_warning = false;
	{
		std::unique_lock lock(_mutex);
		auto it = _settings.find(name);
		if (it == _settings.end())
			return std::unexpected(std::format("No setting named '{}'", name));

		Entry& entry = it->second;
		if (auto allowed = _check_source(entry.info, source); !allowed)
			return allowed;
		if (value) {
			if (auto valid = _validate(entry.info, *value); !valid)
				return valid;
		}

		// A value that is now applied replaces any text kept for it.
		if (auto pending = _pending.find(name); pending != _pending.end()) {
			pending->second.erase(source);
			if (pending->second.empty())
				_pending.erase(pending);
		}

		std::optional<Variant>& layer = entry.layers[std::to_underlying(source)];
		if (layer == value)
			return {};

		const Variant before = _get_effective_value(entry);
		layer = value;
		effective = _get_effective_value(entry);
		if (before == effective)
			return {};

		restart_warning = entry.info.restart_required && _startup_complete;
		for (const auto& [id, callback] : entry.callbacks)
			to_notify.push_back(callback);
	}

	if (restart_warning)
		std::println(std::cerr, "Setting '{}' changed; it takes effect at the next launch", name);
	for (const ChangedCallback& callback : to_notify)
		callback(effective);
	return {};
}

void EngineSettings::register_setting(SettingInfo info) {
	fassert(!info.default_value.is_nil(), std::format("Setting '{}' needs a default value", info.name));

	const std::string name = info.name;
	std::map<SettingSource, std::string> pending;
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

	for (const auto& [source, text] : pending) {
		if (auto applied = set_setting_from_string(name, text, source); !applied)
			std::println(
					std::cerr, "Ignoring {} override for '{}': {}", get_source_name(source), name, applied.error()
			);
	}
}

void EngineSettings::unregister_setting(std::string_view name) {
	std::unique_lock lock(_mutex);
	auto it = _settings.find(name);
	if (it == _settings.end())
		return;

	// The player's values outlive the setting, so the next save still writes them.
	for (SettingSource source : { SettingSource::UserRoaming, SettingSource::UserMachine }) {
		if (const auto& layer = it->second.layers[std::to_underlying(source)])
			_pending[std::string(name)][source] = layer->to_string();
	}
	_settings.erase(it);
}

bool EngineSettings::has_setting(std::string_view name) const {
	std::shared_lock lock(_mutex);
	return _settings.contains(name);
}

std::vector<std::string> EngineSettings::get_setting_names() const {
	std::shared_lock lock(_mutex);
	std::vector<std::string> names;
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
	return _get_effective_value(it->second);
}

SettingSource EngineSettings::get_setting_source(std::string_view name) const {
	std::shared_lock lock(_mutex);
	auto it = _settings.find(name);
	fassert(it != _settings.end(), std::format("No setting named '{}'", name));
	return _get_effective_source(it->second);
}

std::string_view EngineSettings::get_source_name(SettingSource source) {
	switch (source) {
	case SettingSource::Default:
		return "default";
	case SettingSource::Project:
		return "project";
	case SettingSource::UserRoaming:
		return "user_roaming";
	case SettingSource::UserMachine:
		return "user_machine";
	case SettingSource::CommandLine:
		return "command_line";
	}
	std::unreachable();
}

std::expected<void, std::string>
EngineSettings::set_setting(std::string_view name, const Variant& value, SettingSource source) {
	return _write_setting(name, value, source);
}

std::expected<void, std::string>
EngineSettings::set_setting_from_string(std::string_view name, std::string_view text, SettingSource source) {
	VariantType type;
	{
		std::unique_lock lock(_mutex);
		auto it = _settings.find(name);
		if (it == _settings.end()) {
			_pending[std::string(name)].insert_or_assign(source, std::string(text));
			return {};
		}
		if (auto allowed = _check_source(it->second.info, source); !allowed)
			return allowed;
		type = it->second.info.get_type();
	}

	std::expected<void, std::string> result;
	if (auto value = _setting_string_to_variant(type, text))
		result = _write_setting(name, *value, source);
	else
		result = std::unexpected(std::format("Setting '{}': {}", name, value.error()));

	// A player's value that can't apply yet, e.g. a renderer from a not yet loaded extension, is kept.
	const bool is_user = source == SettingSource::UserMachine || source == SettingSource::UserRoaming;
	if (!result && is_user) {
		std::unique_lock lock(_mutex);
		_pending[std::string(name)].insert_or_assign(source, std::string(text));
	}
	return result;
}

std::expected<void, std::string> EngineSettings::set_user_setting(std::string_view name, const Variant& value) {
	auto source = _get_user_source(name);
	if (!source)
		return std::unexpected(source.error());
	return _write_setting(name, value, *source);
}

std::expected<void, std::string> EngineSettings::clear_setting(std::string_view name, SettingSource source) {
	return _write_setting(name, std::nullopt, source);
}

std::expected<void, std::string> EngineSettings::clear_user_setting(std::string_view name) {
	auto source = _get_user_source(name);
	if (!source)
		return std::unexpected(source.error());
	return _write_setting(name, std::nullopt, *source);
}

std::vector<std::string> EngineSettings::get_unconsumed_overrides() const {
	std::shared_lock lock(_mutex);
	std::vector<std::string> names;
	for (const auto& [name, layers] : _pending) {
		if (layers.contains(SettingSource::CommandLine))
			names.push_back(name);
	}
	return names;
}

std::vector<std::pair<std::string, std::string>> EngineSettings::get_layer_values(SettingSource source) const {
	std::shared_lock lock(_mutex);
	std::map<std::string, std::string> values;
	for (const auto& [name, entry] : _settings) {
		if (const auto& layer = entry.layers[std::to_underlying(source)])
			values.emplace(name, layer->to_string());
	}
	for (const auto& [name, layers] : _pending) {
		if (auto text = layers.find(source); text != layers.end())
			values.emplace(name, text->second);
	}
	return { values.begin(), values.end() };
}

void EngineSettings::set_store(SettingScope scope, std::unique_ptr<ISettingsStore> store) {
	_stores[std::to_underlying(scope)] = std::move(store);
}

void EngineSettings::load_user_settings(SettingScope scope) {
	ISettingsStore* store = _stores[std::to_underlying(scope)].get();
	if (!store)
		return;

	auto values = store->load();
	if (!values) {
		std::println(std::cerr, "Couldn't load user settings: {}", values.error());
		return;
	}

	const SettingSource source = _get_source_for_scope(scope);
	for (const auto& [name, text] : *values) {
		if (auto applied = set_setting_from_string(name, text, source); !applied)
			std::println(std::cerr, "Ignoring {} value for '{}': {}", get_source_name(source), name, applied.error());
	}
}

void EngineSettings::save_user_settings() {
	for (SettingScope scope : { SettingScope::Machine, SettingScope::Roaming }) {
		ISettingsStore* store = _stores[std::to_underlying(scope)].get();
		if (!store)
			continue;

		const auto values = get_layer_values(_get_source_for_scope(scope));
		if (auto saved = store->save(values); !saved)
			std::println(std::cerr, "Couldn't save user settings: {}", saved.error());
	}
}

void EngineSettings::clear_stores() {
	for (auto& store : _stores)
		store.reset();
}

void EngineSettings::mark_startup_complete() {
	_startup_complete = true;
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
