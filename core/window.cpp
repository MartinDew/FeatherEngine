module;

#include <SDL3/SDL.h>
#include <SDL3/SDL_events.h>
#include <SDL3/SDL_init.h>
#include <SDL3/SDL_keyboard.h>
#include <SDL3/SDL_video.h>

module feather.core;

import std;

namespace feather {

namespace {

constexpr Notification to_notification(const SDL_Event& event) {
	switch (event.type) {
	case SDL_EVENT_WINDOW_SHOWN:
		return Notification::WINDOW_SHOWN;
	case SDL_EVENT_WINDOW_ENTER_FULLSCREEN:
	case SDL_EVENT_WINDOW_LEAVE_FULLSCREEN:
	case SDL_EVENT_WINDOW_RESIZED:
		return Notification::WINDOW_RESIZED;
	default:
		return Notification::NONE;
	}
}

} //namespace

Window::Window() : _internal_event(), _fullscreen_mode() {
	if (DisplayServer::is_headless()) {
		SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
	}

	if (!SDL_InitSubSystem(SDL_INIT_VIDEO)) {
		fassert(false, SDL_GetError());
	}

	const SDL_DisplayMode* dm = SDL_GetCurrentDisplayMode(SDL_GetPrimaryDisplay());

	if (!dm) {
		fassert(false, SDL_GetError());
	}

	_properties.width = dm->w / 2;
	_properties.height = dm->h / 2;

	auto window_flags = SDL_WINDOW_MOUSE_CAPTURE | SDL_WINDOW_RESIZABLE;

	_internal_window = SDL_CreateWindow("Feather", _properties.width, _properties.height, window_flags);

	SDL_GetWindowPosition(_internal_window, &_properties.x, &_properties.y);

	SDL_AddEventWatch(&Window::_watch_event, this);
}

// The watch holds `this`, so it must be removed before the window dies.
Window::~Window() {
	SDL_RemoveEventWatch(&Window::_watch_event, this);
	if (_internal_window)
		SDL_DestroyWindow(_internal_window);
	SDL_QuitSubSystem(SDL_INIT_VIDEO);
}

bool Window::_watch_event(void* userdata, SDL_Event* event) {
	if (event->type == SDL_EVENT_WINDOW_RESIZED || event->type == SDL_EVENT_WINDOW_EXPOSED) {
		static_cast<Window*>(userdata)->_on_resize();
	}
	else if (event->type == SDL_EVENT_WINDOW_MOVED) {
		static_cast<Window*>(userdata)->_on_move();
	}
	return false;
}

void Window::_on_resize() {
	SDL_GetWindowSizeInPixels(_internal_window, &_properties.width, &_properties.height);
	SDL_LogDebug(0, "Window resized to %dx%d", _properties.width, _properties.height);
}

void Window::_on_move() {
	SDL_GetWindowPosition(_internal_window, &_properties.x, &_properties.y);
	SDL_LogDebug(0, "Window moved to %d,%d", _properties.x, _properties.y);
}

NativeWindowHandle Window::get_native_handle() const {
	const SDL_PropertiesID props = SDL_GetWindowProperties(_internal_window);

	if (SDL_HasProperty(props, SDL_PROP_WINDOW_X11_WINDOW_NUMBER)) {
		return X11WindowHandle {
			.window = static_cast<unsigned long>(SDL_GetNumberProperty(props, SDL_PROP_WINDOW_X11_WINDOW_NUMBER, 0)),
			.display = SDL_GetPointerProperty(props, SDL_PROP_WINDOW_X11_DISPLAY_POINTER, nullptr),
		};
	}
	if (SDL_HasProperty(props, SDL_PROP_WINDOW_WAYLAND_SURFACE_POINTER)) {
		return WaylandWindowHandle {
			.surface = SDL_GetPointerProperty(props, SDL_PROP_WINDOW_WAYLAND_SURFACE_POINTER, nullptr),
			.display = SDL_GetPointerProperty(props, SDL_PROP_WINDOW_WAYLAND_DISPLAY_POINTER, nullptr),
		};
	}
	if (SDL_HasProperty(props, SDL_PROP_WINDOW_WIN32_HWND_POINTER)) {
		return Win32WindowHandle { .hwnd = SDL_GetPointerProperty(props, SDL_PROP_WINDOW_WIN32_HWND_POINTER, nullptr) };
	}
	return std::monostate {};
}

void Window::set_fullscreen_mode(const FullscreenMode mode) const {
	switch (mode) {
	case FullscreenMode::WINDOWED:
		SDL_SetWindowFullscreen(_internal_window, false);
		SDL_SetWindowBordered(_internal_window, true);
		break;
	case FullscreenMode::FULLSCREEN:
		SDL_SetWindowFullscreen(_internal_window, true);
		break;
	case FullscreenMode::BORDERLESS: {
		SDL_SetWindowFullscreen(_internal_window, false);
		SDL_SetWindowBordered(_internal_window, false);

		// TODO remember the old size and position to restore later

		// get display size
		const SDL_DisplayMode* dm = SDL_GetCurrentDisplayMode(SDL_GetPrimaryDisplay());
		if (!dm) {
			std::cerr << SDL_GetError() << std::endl;
			fassert(false);
		}

		SDL_SetWindowSize(_internal_window, dm->w, dm->h);
		SDL_SetWindowPosition(_internal_window, 0, 0);
		SDL_SetWindowResizable(_internal_window, false);
		break;
	}
	default:
		std::unreachable();
		break;
	}
}

void Window::register_notification(Notification notification, const std::function<void()>& delegate) {
	_notification_listeners[std::to_underlying(notification)].subscribe(delegate);
}

bool Window::update() {
	while (SDL_PollEvent(&_internal_event)) {
		switch (_internal_event.type) {
		case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
			SDL_LogDebug(0, "Close window requested");
			return false;
		case SDL_EVENT_KEY_DOWN: {
			// Hard code alt + enter for fullscreen toggle
			if (_internal_event.key.key == SDLK_F11) {
				_fullscreen_mode = (_fullscreen_mode == FullscreenMode::WINDOWED) ? FullscreenMode::FULLSCREEN
																				  : FullscreenMode::WINDOWED;
				set_fullscreen_mode(_fullscreen_mode);
			}
			break;
		}
		}

		auto notification = to_notification(_internal_event);
		_notification_listeners[std::to_underlying(notification)].execute();
	}

	return true;
}

} //namespace feather
