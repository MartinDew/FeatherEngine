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
	_project_path = project_path;

	// Ensure the project path exists
	if (!std::filesystem::exists(_project_path)) {
		std::cerr << "Project path does not exist: " << _project_path.string() << std::endl;
		return false;
	}

	// Search for .fproj file
	for (const auto& entry : std::filesystem::directory_iterator(_project_path)) {
		if (entry.is_regular_file() && entry.path().extension() == ".fproj") {
			_project_name = entry.path().stem().string();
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

} //namespace feather
