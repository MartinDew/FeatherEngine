module;

#include <framework/singleton_helpers.h>

export module feather.core:engine_settings;

import std;
import feather.framework;
import feather.reflection;

export namespace feather {

struct SettingInfo {
	// "category/key"; the category groups the setting in --help and --list-settings.
	std::string name;
	// Also fixes the setting's type: every later value must be of the same VariantType.
	Variant default_value;
	std::string description;
	// Long and short command line flag; an empty cli_long exposes the setting only through --set.
	std::string cli_long;
	char cli_short = 0;
	// Evaluated on use so it can list classes registered after the setting.
	std::function<std::vector<std::string>()> get_allowed_values {};
	// Read once at startup; changing it later has no effect until the engine restarts.
	bool restart_required = true;

	std::string_view get_category() const;
	std::string_view get_key() const;
	VariantType get_type() const { return default_value.get_type(); }
};

// Every setting the engine and its modules expose, by name, holding its value as a Variant.
class FEATHER_CORE_API EngineSettings {
	FDECLARE_SINGLETON(EngineSettings)

public:
	using ChangedCallback = std::function<void(const Variant&)>;

private:
	struct Entry {
		SettingInfo info;
		Variant value;
		std::vector<std::pair<std::size_t, ChangedCallback>> callbacks;
	};

	mutable std::shared_mutex _mutex;
	std::map<std::string, Entry, std::less<>> _settings;
	// Values set before their setting was registered, e.g. --set for a project extension loaded later.
	std::map<std::string, std::string, std::less<>> _pending;
	std::size_t _next_callback_id = 1;
	Delegate<std::string_view>::id_t _class_hook = 0;

	static std::expected<void, std::string> _validate(const SettingInfo& info, const Variant& value);
	// Takes the lock itself and runs callbacks after releasing it, so a callback may read settings.
	std::expected<void, std::string> _write_setting(std::string_view name, const Variant& value);
	// Runs the class's own static _register_settings, if it declares one; inherited ones are skipped.
	static void _register_class_settings(std::string_view class_name);

public:
	EngineSettings();
	~EngineSettings();

	void register_setting(SettingInfo info);
	void unregister_setting(std::string_view name);

	bool has_setting(std::string_view name) const;
	std::vector<std::string> get_setting_names() const;
	std::optional<SettingInfo> get_setting_info(std::string_view name) const;

	Variant get_setting(std::string_view name) const;

	template <VariantCompatible T>
	T get_setting_value(std::string_view name) const {
		auto value = get_setting(name).as<T>();
		fassert(value.has_value(),
				std::format("Setting '{}' is not a {}", name, Variant::get_type_name(get_variant_type<T>())));
		return *value;
	}

	std::expected<void, std::string> set_setting(std::string_view name, const Variant& value);
	// An unregistered name is kept and applied when a setting of that name registers.
	std::expected<void, std::string> set_setting_from_string(std::string_view name, std::string_view text);

	std::vector<std::string> get_unconsumed_overrides() const;

	std::size_t connect_changed(std::string_view name, ChangedCallback callback);
	void disconnect_changed(std::string_view name, std::size_t id);
};

// A setting's name paired with its C++ type, declared once by the owner and used to register and read it.
// T must match the type of the registered default value, which is only checked when the value is read.
template <VariantCompatible T>
class Setting {
	const std::string_view _name;

public:
	constexpr explicit Setting(std::string_view name) : _name(name) {}

	constexpr std::string_view get_name() const { return _name; }
	T get() const { return EngineSettings::get()->get_setting_value<T>(_name); }
	std::expected<void, std::string> set(T value) const {
		return EngineSettings::get()->set_setting(_name, Variant(std::move(value)));
	}
};

} // namespace feather
