module;

#include <framework/singleton_helpers.h>

module feather.core;

import std.compat;

namespace feather {

FSINGLETON_INSTANCE(ProjectSettings);

ProjectSettings::ProjectSettings() : _project_path(FileSystem::get_current_path()) {
	FSINGLETON_CONSTRUCT_INSTANCE()
}

bool ProjectSettings::init(const Path& project_path) {
	auto& fs = *FileSystem::get();
	_project_name.clear();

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

	if (_project_name.empty()) {
		std::cerr << "No .fproj file found in project directory: " << _project_path.string() << std::endl;
		return false;
	}

	return true;
}

std::string ProjectSettings::get_project_name() const {
	return _project_name;
}

std::string ProjectSettings::get_organization() const {
	return organization_setting.get();
}

std::string ProjectSettings::get_application_name() const {
	std::string name = name_setting.get();
	if (!name.empty())
		return name;
	return _project_name.empty() ? "untitled" : _project_name;
}

void ProjectSettings::_register_settings() {
	EngineSettings& settings = *EngineSettings::get();
	settings.register_setting(
			{
					.name = std::string(organization_setting.get_name()),
					.default_value = Variant(std::string("feather")),
					.description = "Organization the game's user:// directory is grouped under",
			}
	);
	settings.register_setting(
			{
					.name = std::string(name_setting.get_name()),
					.default_value = Variant(std::string()),
					.description = "Name of the game's user:// directory; empty uses the .fproj file's name",
			}
	);
}

} //namespace feather
