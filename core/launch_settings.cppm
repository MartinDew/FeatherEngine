module;

export module feather.core:launch_settings;

import std;
import feather.framework;

export namespace feather {

// The command line: the project path plus a flag for every EngineSettings entry that asks for one.
class FEATHER_CORE_API LaunchSettings : public Singleton<LaunchSettings> {
	String _project_path;

public:
	enum class ParseResult {
		Ok,
		ExitSuccess,
		ExitFailure
	};

	LaunchSettings();
	~LaunchSettings();

	// Must run after every startup setting is registered, so --help lists them all.
	ParseResult parse(int argc, char* argv[]);

	const String& get_project_path() const;
};

} //namespace feather
