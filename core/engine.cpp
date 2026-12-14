module feather.core;

import std;

namespace feather {

Engine* Engine::_instance = nullptr;

Engine::Engine() {
	fassert(!_instance);
	_instance = this;
}

Engine::~Engine() {
	_instance = nullptr;
}

Engine& Engine::get() {
	return *_instance;
}

void Engine::_register_settings() {
	[[maybe_unused]] EngineSettings& settings = *EngineSettings::get();
#if EDITOR_BUILD
	settings.register_setting(
			{
					.name = std::string(editor_setting.get_name()),
					.default_value = Variant(false),
					.description = "Run in editor mode",
					.cli_long = "editor",
					.cli_short = 'e',
			}
	);
#endif
#if BETA
	settings.register_setting(
			{
					.name = std::string(demo_setting.get_name()),
					.default_value = Variant(false),
					.description = "Run the demo scene without a project; nothing is saved",
					.cli_long = "demo",
			}
	);
	settings.register_setting(
			{
					.name = std::string(dump_db_setting.get_name()),
					.default_value = Variant(false),
					.description = "Print the class database and exit",
					.cli_long = "dump-db",
			}
	);
#endif
}

bool Engine::is_editor() {
#if EDITOR_BUILD
	return editor_setting.get();
#else
	return false;
#endif
}

bool Engine::is_demo() {
#if BETA
	return demo_setting.get();
#else
	return false;
#endif
}

bool Engine::is_dump_db() {
#if BETA
	return dump_db_setting.get();
#else
	return false;
#endif
}

double Engine::get_current_delta_time() const {
	return _current_dt;
}

} //namespace feather
