export module feather.core:display_server;

import std;
import :engine_settings;
import :window;

export namespace feather {

// Owns the main window. Created before anything that renders.
class FEATHER_CORE_API DisplayServer {
	static DisplayServer* _instance;

	Window _main_window;

public:
	static constexpr Setting<std::string> window_mode_setting { "display/window_mode" };

	DisplayServer();
	~DisplayServer();

	static DisplayServer& get();
	static void register_settings();

	// Headless has no window events; selected by display/window_mode.
	static bool is_headless();

	Window& get_main_window();
};

} //namespace feather
