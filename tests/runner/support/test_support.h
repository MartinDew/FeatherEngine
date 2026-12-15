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

// Points ProjectSettings at a temp project holding `<name>.fproj` and restores the previous project on destruction.
class ProjectScope {
	TempDir _dir;
	feather::Path _previous = feather::ProjectSettings::get()->get_project_path();

public:
	explicit ProjectScope(const std::string& name = "sample") {
		std::ofstream(_dir / (name + ".fproj")) << "{}\n";
		feather::ProjectSettings::get()->init(_dir.get_path());
	}
	~ProjectScope() {
		// The original project path has no .fproj, so init only restores the path and clears the name.
		feather::ProjectSettings::get()->init(_previous);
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
