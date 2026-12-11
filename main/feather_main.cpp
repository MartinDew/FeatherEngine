module feather.main;

import std;
import feather.modules;

namespace feather {

struct Main {
	ClassDB _class_db;
	EngineSettings _engine_settings;
	LaunchSettings _launch_settings;
	ProjectSettings _project_settings;
	FileSystem _filesystem;
	ResourceLoader _resource_loader;

	int exit_code = 0;

	Main(int argc, char* argv[]);
	~Main();
	void setup_db();
	int run(int argc, char* argv[]);
};

Main::Main(int argc, char* argv[]) {
	setup_db();
	exit_code = run(argc, argv);
	unregister_modules();
}

int Main::run(int argc, char* argv[]) {
	const LaunchSettings::ParseResult parsed = _launch_settings.parse(argc, argv);
	if (parsed == LaunchSettings::ParseResult::ExitSuccess)
		return 0;
	if (parsed == LaunchSettings::ParseResult::ExitFailure)
		return 2;

	const bool has_project = _project_settings.init(_launch_settings.get_project_path());
	if (!has_project && !Engine::is_demo() && parsed != LaunchSettings::ParseResult::ListSettings)
		return 1;

	// Machine stores must be installed and loaded here: the window and renderer read their settings next.
	if (!Engine::is_demo()) {
		for (SettingScope scope : { SettingScope::Machine, SettingScope::Roaming })
			_engine_settings.load_user_settings(scope);
	}

	if (parsed == LaunchSettings::ParseResult::ListSettings) {
		_launch_settings.print_settings();
		return 0;
	}

	DefaultEngine engine;
	return engine.run() ? 0 : 1;
}

Main::~Main() {
	// A store may live in an extension's library, which unloads with _resource_loader.
	_engine_settings.clear_stores();
	ClassDB::clear();
}

void Main::setup_db() {
	register_framework_types();
	register_math_types();
	register_reflection_types();
	register_core_types();
	register_resources_types();
	register_rendering_types();
	register_world_types();

	// then register module types
	register_modules();
}

int run(int argc, char* argv[]) {
	Main fmain(argc, argv);
	return fmain.exit_code;
}

} //namespace feather
