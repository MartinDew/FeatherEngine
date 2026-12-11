module feather.core;

import std;

namespace feather {

DisplayServer* DisplayServer::_instance = nullptr;

DisplayServer::DisplayServer() {
	fassert(!_instance);
	_instance = this;
}

DisplayServer::~DisplayServer() {
	_instance = nullptr;
}

DisplayServer& DisplayServer::get() {
	return *_instance;
}

void DisplayServer::_register_settings() {
	EngineSettings::get()->register_setting(
			{
					.name = std::string(window_mode_setting.get_name()),
					.default_value = Variant(std::string("windowed")),
					.description = "The window mode to use",
					.cli_long = "window-mode",
					.cli_short = 'w',
					.get_allowed_values = [] { return std::vector<std::string> { "windowed", "headless" }; },
					.user_scope = SettingScope::Machine,
			}
	);
}

bool DisplayServer::is_headless() {
	// The registry validates the value, so anything but "windowed" is headless.
	static const bool headless = window_mode_setting.get() == "headless";
	return headless;
}

Window& DisplayServer::get_main_window() {
	return _main_window;
}

} //namespace feather
