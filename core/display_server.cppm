module;

#include <framework/reflection_macros.h>

#ifndef FEATHER_REFLECTION_PARSER
#include "display_server.gen.h"
#endif

export module feather.core:display_server;

import std.compat;
import feather.framework;
import :display_events;
import :engine_settings;
import :input;
import :window;

export namespace feather {

// Owns every window and the SDL event queue. Created before anything that renders; main thread only.
class FEATHER_CORE_API DisplayServer : public Singleton<DisplayServer> {
	FCLASS(novtable);

public:
	using EventDelegate = Delegate<const DisplayEvent&>;
	// Runs on a scheduler worker with one window's events for the frame.
	using WindowJob = std::function<void(std::span<const DisplayEvent>)>;

private:
	struct WindowEntry {
		std::unique_ptr<Window> window;
		EventDelegate listeners;
		std::vector<WindowJob> jobs;
	};

	std::vector<WindowEntry> _windows;
	EventDelegate _listeners;
	Input _input;
	std::thread::id _main_thread;

	WindowEntry* _find_window(WindowID id);
	void _run_window_jobs(std::span<const DisplayEvent> events);

	[[method]]
	static void _register_settings();

public:
	static constexpr Setting<String> window_mode_setting { "display/window_mode" };

	DisplayServer();
	~DisplayServer();

	// Headless has no window events; selected by display/window_mode.
	static bool is_headless();

	Window& get_main_window();

	// Drains the event queue and notifies subscribers; false once the engine should quit.
	bool process_events();
	const Input& get_input() const { return _input; }

	EventDelegate::id_t subscribe(const EventDelegate::DelegateFuncType& listener);
	void unsubscribe(EventDelegate::id_t id);
	void subscribe_window(WindowID window, const EventDelegate::DelegateFuncType& listener);
	// Every window's jobs run in parallel and finish before process_events returns.
	void subscribe_window_job(WindowID window, WindowJob job);
};

} //namespace feather
