module;

#include <SDL3/SDL_events.h>

export module feather.core:window;

import std;
import feather.framework;
import :notification;

export namespace feather {

class FEATHER_CORE_API Window {
public:
	struct WindowProperties {
		int width;
		int height;
		int x;
		int y;
	};

	enum class FullscreenMode {
		WINDOWED,
		FULLSCREEN,
		BORDERLESS
	};

private:
	SDL_Window* _internal_window = nullptr;

	WindowProperties _properties;
	FullscreenMode _fullscreen_mode;

	using NotificationDelegate = Delegate<>;
	std::array<NotificationDelegate, std::to_underlying(Notification::COUNT)> _notification_listeners;

	// TODO: cleanup into single event and use proper feather type for these
	Delegate<SDL_MouseButtonEvent> _mouse_button_notification_listener;
	Delegate<SDL_MouseMotionEvent> _mouse_motion_notification_listener;
	Delegate<SDL_MouseWheelEvent> _mouse_wheel_notification_listener;
	Delegate<SDL_KeyboardEvent> _key_notification_listener;

	static bool _watch_event(void* userdata, SDL_Event* event);
	void _on_resize();
	void _on_move();

public:
	Window();
	~Window();
	Window(const Window&) = delete;
	Window& operator=(const Window&) = delete;

	// Resolve events
	bool update();

	inline SDL_Window* get_internal_window() const { return _internal_window; }

	const WindowProperties& properties = _properties;
	const FullscreenMode& fullscreen_mode = _fullscreen_mode;

	void set_fullscreen_mode(const FullscreenMode mode) const;
	void register_notification(Notification notification, const std::function<void()>& delegate);

	void register_mouse_button_notification(const std::function<void(SDL_MouseButtonEvent)>& delegate);
	void register_mouse_motion_notification(const std::function<void(SDL_MouseMotionEvent)>& delegate);
	void register_mouse_wheel_notification(const std::function<void(SDL_MouseWheelEvent)>& delegate);
	void register_key_notification(const std::function<void(SDL_KeyboardEvent)>& delegate);
};

} //namespace feather
