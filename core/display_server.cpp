module;
#include <framework/singleton_helpers.h>

module feather.core;

import std;

namespace feather {

FSINGLETON_INSTANCE(DisplayServer);

DisplayServer::DisplayServer() = default;

DisplayServer::~DisplayServer() = default;

void DisplayServer::_register_settings() {
	EngineSettings::get()->register_setting(
			{
					.name = String(window_mode_setting.get_name()),
					.default_value = Variant(String("windowed")),
					.description = "The window mode to use",
					.cli_long = "window-mode",
					.cli_short = 'w',
					.get_allowed_values = [] { return std::vector<String> { "windowed", "headless" }; },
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
