module feather.main;

import std;
import feather.modules;

namespace feather {

struct Main {
	ClassDB _class_db;
	EngineSettings _engine_settings;
	LaunchSettings _launch_settings;
	ProjectSettings _project_settings;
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
	switch (_launch_settings.parse(argc, argv)) {
	case LaunchSettings::ParseResult::Ok:
		break;
	case LaunchSettings::ParseResult::ExitSuccess:
		return 0;
	case LaunchSettings::ParseResult::ExitFailure:
		return 2;
	}

	if (!_project_settings.init(_launch_settings.get_project_path()) && !Engine::is_demo())
		return 1;

	DefaultEngine engine;
	return engine.run() ? 0 : 1;
}

Main::~Main() {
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

	DisplayServer::register_settings();
	Engine::register_settings();
	RenderingServer::register_settings();
}

int run(int argc, char* argv[]) {
	Main fmain(argc, argv);
	return fmain.exit_code;
}

} //namespace feather
