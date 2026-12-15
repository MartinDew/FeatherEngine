#pragma once

// Include after the module imports: the helpers rely on `std` and `feather` being importable names.

// A directory made unique per instance and removed with it.
class TempDir {
	std::filesystem::path _path;

public:
	TempDir() {
		static std::atomic<int> counter { 0 };
		const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
		_path = std::filesystem::temp_directory_path() / std::format("feather_test_{}_{}", stamp, counter.fetch_add(1));
		std::filesystem::remove_all(_path);
		std::filesystem::create_directories(_path);
		_path = std::filesystem::canonical(_path);
	}
	~TempDir() {
		std::error_code ec;
		std::filesystem::remove_all(_path, ec);
	}
	TempDir(const TempDir&) = delete;
	TempDir& operator=(const TempDir&) = delete;

	const std::filesystem::path& get_path() const { return _path; }
	std::filesystem::path operator/(const std::filesystem::path& child) const { return _path / child; }
};

// Whether a value for `name` from `source` is still waiting for its setting to register.
inline bool
has_unconsumed_override(std::string_view name, feather::SettingSource source = feather::SettingSource::CommandLine) {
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
		std::ofstream(_dir / (name + ".fproj")) << "{}\n";
		feather::ProjectSettings::get()->init(_dir.get_path());
	}
	ProjectScope(const ProjectScope&) = delete;
	ProjectScope& operator=(const ProjectScope&) = delete;

	const std::filesystem::path& get_path() const { return _dir.get_path(); }
	std::filesystem::path operator/(const std::filesystem::path& child) const { return _dir / child; }
};

// Gives user:// a throwaway directory named for this test run and deletes it again.
class UserDirScope {
	feather::Path _path;

public:
	UserDirScope() {
		static std::atomic<int> counter { 0 };
		auto& settings = *feather::EngineSettings::get();
		const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
		(void)settings.set_setting(
				"application/organization",
				feather::Variant(std::string("feather_tests")),
				feather::SettingSource::CommandLine
		);
		(void)settings.set_setting(
				"application/name",
				feather::Variant(std::format("run_{}_{}", stamp, counter.fetch_add(1))),
				feather::SettingSource::CommandLine
		);
		_path = feather::FileSystem::get()->get_user_data_path();
	}
	~UserDirScope() {
		auto& settings = *feather::EngineSettings::get();
		std::error_code ec;
		std::filesystem::remove_all(_path, ec);
		(void)settings.clear_setting("application/organization", feather::SettingSource::CommandLine);
		(void)settings.clear_setting("application/name", feather::SettingSource::CommandLine);
	}
	UserDirScope(const UserDirScope&) = delete;
	UserDirScope& operator=(const UserDirScope&) = delete;

	const feather::Path& get_path() const { return _path; }
};
