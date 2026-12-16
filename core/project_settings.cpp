module;

#include <framework/singleton_helpers.h>

module feather.core;

import std.compat;

namespace feather {

FSINGLETON_INSTANCE(ProjectSettings);

ProjectSettings::~ProjectSettings() {
	_instance = nullptr;
}

ProjectSettings::ProjectSettings() : _project_path(FileSystem::get_current_path()) {
	FSINGLETON_CONSTRUCT_INSTANCE()
}

bool ProjectSettings::init(const Path& project_path) {
	auto& fs = *FileSystem::get();

	// Absolute, so res:// paths and the resource cache keys built from them survive a working-directory change.
	std::error_code ec;
	_project_path = std::filesystem::absolute(fs.localize_path(project_path), ec).lexically_normal();
	if (ec)
		_project_path = project_path;

	// Ensure the project path exists
	if (!fs.exists(_project_path)) {
		std::cerr << "Project path does not exist: " << _project_path.string() << std::endl;
		return false;
	}

	// Search for .fproj file
	for (const Path& entry : fs.list_directory(_project_path)) {
		if (fs.is_file(entry) && entry.extension() == ".fproj") {
			_project_name = entry.stem().string();
			break;
		}
	}

#if EDITOR_BUILD
	if (_project_name.empty() && create_setting.get()) {
		_project_name = new_project_name_setting.get();
		if (_project_name.empty()) {
			std::cout << "Write a project name\n";
			std::cin >> _project_name;
		}
	}
#endif

	if (_project_name.empty()) {
		std::cerr << "No .fproj file found in project directory: " << _project_path.string() << std::endl;
		return false;
	}

	return true;
}

#if EDITOR_BUILD
bool ProjectSettings::is_create_requested() const {
	return create_setting.get();
}
#endif

String ProjectSettings::get_project_name() const {
	return _project_name;
}

String ProjectSettings::get_organization() const {
	return organization_setting.get();
}

String ProjectSettings::get_application_name() const {
	String name = name_setting.get();
	if (!name.empty())
		return name;
	return _project_name.empty() ? "untitled" : _project_name;
}

void ProjectSettings::_register_settings() {
	EngineSettings& settings = *EngineSettings::get();
	settings.register_setting(
			{
					.name = String(organization_setting.get_name()),
					.default_value = Variant(String("feather")),
					.description = "Organization the game's user:// directory is grouped under",
			}
	);
	settings.register_setting(
			{
					.name = String(name_setting.get_name()),
					.default_value = Variant(String()),
					.description = "Name of the game's user:// directory; empty uses the .fproj file's name",
			}
	);

#if EDITOR_BUILD
	settings.register_setting(
			{
					.name = "application/create",
					.default_value = false,
					.description = "Creates the project's .fproj file when it doesn't exist yet, asking for a name; an "
								   "existing one is left alone",
					.cli_long = "create-project",
			}
	);
	settings.register_setting(
			{
					.name = "application/new_project_name",
					.default_value = Variant(String()),
					.description =
							"Name for --create-project, which skips the name prompt; only useful for unattended runs",
					.cli_long = "new-project-name",
			}
	);
#endif
}

} //namespace feather
