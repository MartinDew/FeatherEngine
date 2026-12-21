module;

#include <SDL3/SDL.h>

module feather.core;

import std.compat;
import flight;

namespace feather {

namespace {

Key to_key(SDL_Keycode code) {
	const auto offset = [](Key first, uint32_t index) { return static_cast<Key>(std::to_underlying(first) + index); };
	if (code >= SDLK_A && code <= SDLK_Z)
		return offset(Key::A, code - SDLK_A);
	if (code >= SDLK_0 && code <= SDLK_9)
		return offset(Key::NUM_0, code - SDLK_0);
	if (code >= SDLK_F1 && code <= SDLK_F12)
		return offset(Key::F1, code - SDLK_F1);

	switch (code) {
	case SDLK_UP:
		return Key::UP;
	case SDLK_DOWN:
		return Key::DOWN;
	case SDLK_LEFT:
		return Key::LEFT;
	case SDLK_RIGHT:
		return Key::RIGHT;
	case SDLK_SPACE:
		return Key::SPACE;
	case SDLK_RETURN:
		return Key::ENTER;
	case SDLK_ESCAPE:
		return Key::ESCAPE;
	case SDLK_TAB:
		return Key::TAB;
	case SDLK_BACKSPACE:
		return Key::BACKSPACE;
	case SDLK_DELETE:
		return Key::DELETE_KEY;
	case SDLK_LSHIFT:
		return Key::LEFT_SHIFT;
	case SDLK_RSHIFT:
		return Key::RIGHT_SHIFT;
	case SDLK_LCTRL:
		return Key::LEFT_CTRL;
	case SDLK_RCTRL:
		return Key::RIGHT_CTRL;
	case SDLK_LALT:
		return Key::LEFT_ALT;
	case SDLK_RALT:
		return Key::RIGHT_ALT;
	default:
		return Key::UNKNOWN;
	}
}

std::optional<MouseButton> to_mouse_button(uint8_t button) {
	switch (button) {
	case SDL_BUTTON_LEFT:
		return MouseButton::LEFT;
	case SDL_BUTTON_MIDDLE:
		return MouseButton::MIDDLE;
	case SDL_BUTTON_RIGHT:
		return MouseButton::RIGHT;
	case SDL_BUTTON_X1:
		return MouseButton::X1;
	case SDL_BUTTON_X2:
		return MouseButton::X2;
	default:
		return std::nullopt;
	}
}

// Window sizes are filled in by the caller, which owns the windows.
std::optional<DisplayEvent> to_display_event(const SDL_Event& event) {
	switch (event.type) {
	case SDL_EVENT_QUIT:
		return QuitRequested {};
	case SDL_EVENT_WINDOW_RESIZED:
	case SDL_EVENT_WINDOW_ENTER_FULLSCREEN:
	case SDL_EVENT_WINDOW_LEAVE_FULLSCREEN:
		return WindowResized { .window = { event.window.windowID } };
	case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
		return WindowCloseRequested { .window = { event.window.windowID } };
	case SDL_EVENT_WINDOW_FOCUS_GAINED:
	case SDL_EVENT_WINDOW_FOCUS_LOST:
		return WindowFocusChanged { .window = { event.window.windowID },
									.focused = event.type == SDL_EVENT_WINDOW_FOCUS_GAINED };
	case SDL_EVENT_KEY_DOWN:
	case SDL_EVENT_KEY_UP:
		return KeyEvent { .window = { event.key.windowID },
						  .key = to_key(event.key.key),
						  .pressed = event.key.down,
						  .repeat = event.key.repeat };
	case SDL_EVENT_MOUSE_BUTTON_DOWN:
	case SDL_EVENT_MOUSE_BUTTON_UP: {
		const std::optional<MouseButton> button = to_mouse_button(event.button.button);
		if (!button)
			return std::nullopt;
		return MouseButtonEvent { .window = { event.button.windowID },
								  .button = *button,
								  .pressed = event.button.down,
								  .x = event.button.x,
								  .y = event.button.y };
	}
	case SDL_EVENT_MOUSE_MOTION:
		return MouseMotionEvent { .window = { event.motion.windowID },
								  .x = event.motion.x,
								  .y = event.motion.y,
								  .delta_x = event.motion.xrel,
								  .delta_y = event.motion.yrel };
	case SDL_EVENT_MOUSE_WHEEL:
		return MouseWheelEvent { .window = { event.wheel.windowID }, .x = event.wheel.x, .y = event.wheel.y };
	default:
		return std::nullopt;
	}
}

} //namespace

DisplayServer::DisplayServer() : _main_thread(std::this_thread::get_id()) {
	if (is_headless())
		SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");

	if (!SDL_InitSubSystem(SDL_INIT_VIDEO))
		fassert(false, SDL_GetError());

	_windows.push_back({ .window = std::make_unique<Window>() });
}

DisplayServer::~DisplayServer() {
	_windows.clear();
	SDL_QuitSubSystem(SDL_INIT_VIDEO);
}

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
	return *_windows.front().window;
}

DisplayServer::WindowEntry* DisplayServer::_find_window(WindowID id) {
	const auto it =
			std::ranges::find_if(_windows, [id](const WindowEntry& entry) { return entry.window->get_id() == id; });
	return it == _windows.end() ? nullptr : &*it;
}

bool DisplayServer::process_events() {
	fassert(std::this_thread::get_id() == _main_thread, "process_events: SDL events belong to the main thread");
	_input.begin_frame();

	std::vector<DisplayEvent> events;
	SDL_Event sdl_event;
	while (SDL_PollEvent(&sdl_event)) {
		std::optional<DisplayEvent> event = to_display_event(sdl_event);
		if (!event)
			continue;

		if (auto* resized = std::get_if<WindowResized>(&*event)) {
			const WindowEntry* entry = _find_window(resized->window);
			if (!entry)
				continue;
			const auto [width, height] = entry->window->get_size();
			resized->width = width;
			resized->height = height;
		}
		events.push_back(std::move(*event));
	}

	bool running = true;
	for (const DisplayEvent& event : events) {
		_input.apply(event);

		const auto* close = std::get_if<WindowCloseRequested>(&event);
		if (std::holds_alternative<QuitRequested>(event) || (close && close->window == get_main_window().get_id()))
			running = false;

		_listeners.execute(event);
		if (WindowEntry* entry = _find_window(get_window_id(event)))
			entry->listeners.execute(event);
	}

	_run_window_jobs(events);
	return running;
}

void DisplayServer::_run_window_jobs(std::span<const DisplayEvent> events) {
	// One scheduler job per window, so a window's jobs never run concurrently with each other.
	std::vector<std::vector<DisplayEvent>> buckets(_windows.size());
	std::vector<flight::Job<void>> running;
	for (size_t i = 0; i < _windows.size(); ++i) {
		const WindowEntry& entry = _windows[i];
		if (entry.jobs.empty())
			continue;

		const WindowID id = entry.window->get_id();
		std::ranges::copy_if(events, std::back_inserter(buckets[i]), [id](const DisplayEvent& event) {
			return get_window_id(event) == id;
		});
		if (buckets[i].empty())
			continue;

		running.push_back(JobScheduler::get()->flight::Scheduler::schedule([&jobs = entry.jobs, &bucket = buckets[i]] {
			for (const WindowJob& job : jobs)
				job(bucket);
		}));
	}

	for (flight::Job<void>& job : running)
		job.wait();
}

DisplayServer::EventDelegate::id_t DisplayServer::subscribe(const EventDelegate::DelegateFuncType& listener) {
	return _listeners.subscribe(listener);
}

void DisplayServer::unsubscribe(EventDelegate::id_t id) {
	_listeners.remove(id);
}

void DisplayServer::subscribe_window(WindowID window, const EventDelegate::DelegateFuncType& listener) {
	WindowEntry* entry = _find_window(window);
	fassert(entry, "subscribe_window: unknown window");
	entry->listeners.subscribe(listener);
}

void DisplayServer::subscribe_window_job(WindowID window, WindowJob job) {
	WindowEntry* entry = _find_window(window);
	fassert(entry, "subscribe_window_job: unknown window");
	entry->jobs.push_back(std::move(job));
}

} //namespace feather
