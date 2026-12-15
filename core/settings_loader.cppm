module;

export module feather.core:settings_loader;

import std;
import feather.framework;
import :engine_settings;
import :toml_serializer;

export namespace feather {

// Fills the Project layer from <project>.fproj and the User layer from the player's .fsettings files in user://,
// and writes the player's values back. All three files are TOML (see TomlSerializer).
class FEATHER_CORE_API SettingsLoader {
	struct File {
		Path path;
		SettingSource source;
		// Only the settings with this user scope are saved to the file.
		std::optional<SettingScope> scope;
		// A file that failed to parse is never saved over, so the player's text isn't lost to a typo.
		bool loaded = false;
		// What the file held, so values of settings that never registered survive a save.
		std::vector<TomlSerializer::Entry> entries;
	};

	std::vector<File> _project_files;
	std::vector<File> _user_files;

	// Parses the files on the job scheduler, then applies each in order so warnings and overrides are deterministic.
	static void _load(std::span<File> files);

public:
	// Needs ProjectSettings::init to have found the .fproj.
	void load_project();
	// After load_project: the user:// directory is named by the application settings the project file may set.
	void load_user();
	void save_user() const;
};

} // namespace feather
