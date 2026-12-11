module;

#include <framework/singleton_helpers.h>

export module feather.core:launch_settings;

import std;
import feather.framework;

export namespace feather {

// The command line: the project path plus a flag for every EngineSettings entry that asks for one.
class FEATHER_CORE_API LaunchSettings {
	FDECLARE_SINGLETON(LaunchSettings)

	Path _project_path;

public:
	enum class ParseResult {
		Ok,
		ExitSuccess,
		ExitFailure,
		// --list-settings was given; the caller prints once it has loaded every settings layer.
		ListSettings
	};

	LaunchSettings();
	~LaunchSettings();

	// Must run after every startup setting is registered, so --help lists them all.
	ParseResult parse(int argc, char* argv[]);

	const Path& get_project_path() const;

	void print_settings() const;
};

} //namespace feather
