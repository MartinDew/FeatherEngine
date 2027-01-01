#pragma once

// Include after the module imports: the helpers rely on `std` and `feather` being importable names.

// Test paths are feather Strings; std::filesystem calls go through these.
inline std::filesystem::path to_fs(const feather::String& path) {
	return std::filesystem::path(std::u8string_view(reinterpret_cast<const char8_t*>(path.data()), path.size()));
}

inline feather::String from_fs(const std::filesystem::path& path) {
	const std::u8string utf8 = path.generic_u8string();
	return feather::String(reinterpret_cast<const char*>(utf8.data()), utf8.size());
}

// A directory made unique per instance and removed with it.
class TempDir {
	feather::String _path;

public:
	TempDir() {
		static std::atomic<int> counter { 0 };
		const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
		const std::filesystem::path path =
				std::filesystem::temp_directory_path() / std::format("feather_test_{}_{}", stamp, counter.fetch_add(1));
		std::filesystem::remove_all(path);
		std::filesystem::create_directories(path);
		_path = from_fs(std::filesystem::canonical(path));
	}
	~TempDir() {
		std::error_code ec;
		std::filesystem::remove_all(to_fs(_path), ec);
	}
	TempDir(const TempDir&) = delete;
	TempDir& operator=(const TempDir&) = delete;

	const feather::String& get_path() const { return _path; }
	feather::String operator/(std::string_view child) const { return _path.path_join(child); }
};

// Whether a value for `name` from `source` is still waiting for its setting to register.
inline bool has_unconsumed_override(
		std::string_view name,
		feather::SettingSource source = feather::SettingSource::CommandLine
) {
	return std::ranges::contains(
			feather::EngineSettings::get()->get_unconsumed_overrides(),
			std::pair<feather::String, feather::SettingSource>(name, source)
	);
}

// The process-wide ProjectSettings, defined by the runner's main.cpp.
std::optional<feather::ProjectSettings>& get_project_settings_slot();

// Gives the test its own uninitialized ProjectSettings and puts a fresh one back on destruction.
class ProjectSettingsScope {
	static void _replace() {
		auto& slot = get_project_settings_slot();
		slot.reset();
		slot.emplace();
	}

public:
	ProjectSettingsScope() { _replace(); }
	~ProjectSettingsScope() { _replace(); }
	ProjectSettingsScope(const ProjectSettingsScope&) = delete;
	ProjectSettingsScope& operator=(const ProjectSettingsScope&) = delete;
};

// Gives the test its own ProjectSettings pointed at a temp project holding `<name>.fproj`.
class ProjectScope : ProjectSettingsScope {
	TempDir _dir;

public:
	explicit ProjectScope(const std::string& name = "sample") {
		std::ofstream(to_fs(_dir / (name + ".fproj"))) << "{}\n";
		feather::ProjectSettings::get()->init(_dir.get_path());
	}
	ProjectScope(const ProjectScope&) = delete;
	ProjectScope& operator=(const ProjectScope&) = delete;

	const feather::String& get_path() const { return _dir.get_path(); }
	feather::String operator/(std::string_view child) const { return _dir / child; }
};

// Gives user:// a throwaway directory named for this test run and deletes it again, restoring
// the command line values it replaced.
class UserDirScope {
	static constexpr std::string_view organization_name = "application/organization";
	static constexpr std::string_view application_name = "application/name";

	feather::String _path;
	std::optional<feather::Variant> _previous_organization;
	std::optional<feather::Variant> _previous_application;

	static std::optional<feather::Variant> _get_command_line_value(std::string_view name) {
		for (auto& [key, value] : feather::EngineSettings::get()->get_layer_values(feather::SettingSource::CommandLine))
		{
			if (key == name)
				return value;
		}
		return std::nullopt;
	}
	static void _restore(std::string_view name, const std::optional<feather::Variant>& previous) {
		auto& settings = *feather::EngineSettings::get();
		if (previous)
			(void)settings.set_setting(name, *previous, feather::SettingSource::CommandLine);
		else
			(void)settings.clear_setting(name, feather::SettingSource::CommandLine);
	}

public:
	UserDirScope() {
		static std::atomic<int> counter { 0 };
		auto& settings = *feather::EngineSettings::get();
		_previous_organization = _get_command_line_value(organization_name);
		_previous_application = _get_command_line_value(application_name);
		const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
		(void)settings.set_setting(
				organization_name, feather::Variant(std::string("feather_tests")), feather::SettingSource::CommandLine
		);
		(void)settings.set_setting(
				application_name,
				feather::Variant(std::format("run_{}_{}", stamp, counter.fetch_add(1))),
				feather::SettingSource::CommandLine
		);
		_path = feather::FileSystem::get()->get_user_data_path();
	}
	~UserDirScope() {
		// The preferences path ends in a separator, so the run directory is the path without it.
		const std::filesystem::path run = to_fs(_path.get_file().is_empty() ? _path.get_base_dir() : _path);
		std::error_code ec;
		std::filesystem::remove_all(run, ec);
		// Only an empty directory goes: the organization directory is shared by every scope.
		std::filesystem::remove(run.parent_path(), ec);
		_restore(organization_name, _previous_organization);
		_restore(application_name, _previous_application);
	}
	UserDirScope(const UserDirScope&) = delete;
	UserDirScope& operator=(const UserDirScope&) = delete;

	const feather::String& get_path() const { return _path; }
};

// The engine's own constants are data members of exported classes, which a shared build can't import,
// so tests spell the same names and values themselves.
inline constexpr size_t test_npos = std::string_view::npos;

namespace test_settings {

inline constexpr feather::Setting<std::string> renderer_setting { "rendering/renderer" };
inline constexpr feather::Setting<bool> single_thread_setting { "rendering/single_thread" };
inline constexpr feather::Setting<std::string> organization_setting { "application/organization" };
inline constexpr feather::Setting<std::string> name_setting { "application/name" };
inline constexpr feather::Setting<std::string> window_mode_setting { "display/window_mode" };
inline constexpr feather::Setting<bool> editor_setting { "engine/editor" };
inline constexpr feather::Setting<bool> demo_setting { "engine/demo" };
inline constexpr feather::Setting<bool> dump_db_setting { "engine/dump_db" };

} // namespace test_settings
