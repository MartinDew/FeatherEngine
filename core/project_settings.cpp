module;

#if defined(_WIN32) || defined(_WIN64)
#include <shlobj.h>
#elif defined(__APPLE__) || defined(__linux__)
#include <pwd.h>
#include <sys/types.h>
#include <unistd.h>
#endif

#include <SDL3/SDL_filesystem.h>

#include <framework/singleton_helpers.h>

module feather.core;

import std.compat;

namespace feather {

FSINGLETON_INSTANCE(ProjectSettings);

ProjectSettings::ProjectSettings() : _project_path(FileSystem::current_path()) {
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

// Swaps the `scheme` prefix of `path` for `root`, joined by exactly one separator.
static void replace_scheme(std::string& path, std::string_view scheme, std::string root) {
	std::string_view rest = std::string_view(path).substr(scheme.size());
	while (rest.starts_with('/') || rest.starts_with('\\'))
		rest.remove_prefix(1);
	if (!root.empty() && root.back() != '/' && root.back() != '\\')
		root += '/';
	path = root + std::string(rest);
}

Path ProjectSettings::localize_path(const Path& path) {
	std::string new_path = path.string();

	if (new_path.starts_with("res://")) {
		replace_scheme(new_path, "res://", get_project_path().string());
	}
	else if (new_path.starts_with("engine://")) {
		// The directory holding the feather executable.
		const char* engine_path = SDL_GetBasePath();
		replace_scheme(new_path, "engine://", engine_path ? engine_path : FileSystem::current_path().string());
	}
	else if (new_path.starts_with("sys://")) {
#if defined(_WIN32) || defined(_WIN64)
		char sys_root[MAX_PATH];
		GetSystemWindowsDirectoryA(sys_root, MAX_PATH);
		replace_scheme(new_path, "sys://", std::string(1, sys_root[0]) + ":\\");
#else
		replace_scheme(new_path, "sys://", "/");
#endif
	}
	else if (new_path.starts_with("home://")) {
#if defined(_WIN32) || defined(_WIN64)
		char home[MAX_PATH];
		std::string home_path =
				SUCCEEDED(SHGetFolderPathA(NULL, CSIDL_PROFILE, NULL, 0, home)) ? std::string(home) : "C:\\Users";
#elif defined(__APPLE__) || defined(__linux__)
		const char* home = std::getenv("HOME");
		if (!home) {
			const struct passwd* pw = getpwuid(getuid());
			home = pw ? pw->pw_dir : nullptr;
		}
		std::string home_path = home ? home : FileSystem::current_path().string();
#endif
		replace_scheme(new_path, "home://", home_path);
	}

	Path npath(new_path);
	npath.make_preferred();
	return npath;
}

} //namespace feather
