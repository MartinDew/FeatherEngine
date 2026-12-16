module;

#include <SDL3/SDL_events.h>

export module feather.core:window;

import std;
import feather.framework;
import :notification;

export namespace feather {

// Raw OS handles, copied by value so the render thread never touches the Window.
struct X11WindowHandle {
	unsigned long window;
	void* display;
};

struct WaylandWindowHandle {
	void* surface;
	void* display;
};

struct Win32WindowHandle {
	void* hwnd;
};

// monostate under the headless dummy video driver, which has no native surface.
using NativeWindowHandle = std::variant<std::monostate, X11WindowHandle, WaylandWindowHandle, Win32WindowHandle>;

class FEATHER_CORE_API Window {
public:
	struct Size {
		int width;
		int height;
	};

	struct Position {
		int x;
		int y;
	};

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
	SDL_Event _internal_event;

	WindowProperties _properties;
	FullscreenMode _fullscreen_mode;

	using NotificationDelegate = Delegate<>;
	std::array<NotificationDelegate, std::to_underlying(Notification::COUNT)> _notification_listeners;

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

	Size get_size() const { return { _properties.width, _properties.height }; }
	Position get_position() const { return { _properties.x, _properties.y }; }
	NativeWindowHandle get_native_handle() const;

	const FullscreenMode& fullscreen_mode = _fullscreen_mode;

	void set_fullscreen_mode(const FullscreenMode mode) const;
	void register_notification(Notification notification, const std::function<void()>& delegate);
};

} //namespace feather
