module;

#ifdef _WIN32
#include <windows.h>
#endif

module feather.core;

import std.compat;

namespace feather {

#if EDITOR_BUILD
// Windows console input arrives in the console's code page, not UTF-8.
static String console_to_utf8(const std::string& input) {
#ifdef _WIN32
	const int size = static_cast<int>(input.size());
	std::wstring wide(MultiByteToWideChar(GetConsoleCP(), 0, input.data(), size, nullptr, 0), L'\0');
	MultiByteToWideChar(GetConsoleCP(), 0, input.data(), size, wide.data(), static_cast<int>(wide.size()));
	const std::u8string utf8 = std::filesystem::path(wide).u8string();
	return String(reinterpret_cast<const char*>(utf8.data()), utf8.size());
#else
	return input;
#endif
}
#endif

ProjectSettings::~ProjectSettings() {}

ProjectSettings::ProjectSettings() : _project_path(FileSystem::get_current_path()) {}

bool ProjectSettings::init(const String& project_path) {
	auto& fs = *FileSystem::get();

	// Absolute, so res:// paths and the resource cache keys built from them survive a working-directory change.
	_project_path = fs.get_absolute_path(project_path);

	// Ensure the project path exists
	if (!fs.exists(_project_path)) {
		std::cerr << "Project path does not exist: " << _project_path << std::endl;
		return false;
	}

	// Search for .fproj file
	for (const String& entry : fs.list_directory(_project_path)) {
		if (fs.is_file(entry) && entry.get_extension() == "fproj") {
			_project_name = entry.get_file().get_basename();
			break;
		}
	}

#if EDITOR_BUILD
	if (_project_name.empty() && create_setting.get()) {
		_project_name = new_project_name_setting.get();
		if (_project_name.empty()) {
			std::cout << "Write a project name\n";
			std::string input;
			std::cin >> input;
			_project_name = console_to_utf8(input);
		}
	}
#endif

	if (_project_name.empty()) {
		std::cerr << "No .fproj file found in project directory: " << _project_path << std::endl;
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
