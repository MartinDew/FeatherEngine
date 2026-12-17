module;

#include <framework/reflection_macros.h>
#include <framework/singleton_helpers.h>

#ifndef FEATHER_REFLECTION_PARSER
#include "display_server.gen.h"
#endif

export module feather.core:display_server;

import std;
import :engine_settings;
import :window;

export namespace feather {

// Owns the main window. Created before anything that renders.
class FEATHER_CORE_API DisplayServer {
	FCLASS(novtable);

	FDECLARE_SINGLETON(DisplayServer);

	Window _main_window;

	[[method]]
	static void _register_settings();

public:
	static constexpr Setting<String> window_mode_setting { "display/window_mode" };

	DisplayServer();
	~DisplayServer();

	// Headless has no window events; selected by display/window_mode.
	static bool is_headless();

	Window& get_main_window();
};

} //namespace feather
