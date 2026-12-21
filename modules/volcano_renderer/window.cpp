module;

#include <SDL3/SDL_video.h>

#if defined(__linux__)
#include <X11/Xlib.h>
#include <wayland-client.h>
#endif

#if defined(_WIN32)
#include <Windows.h>
#endif

module feather.volcano_renderer;

import Vex;
import :base_types;

namespace feather
{

vex::PlatformWindowHandle create_vex_window(Window& window)
{
	SDL_Window* internal_window = window.get_internal_window();

	vex::PlatformWindowHandle vex_window;
	auto pid = SDL_GetWindowProperties(internal_window);
#if (__linux__)
	if (SDL_HasProperty(pid, SDL_PROP_WINDOW_X11_WINDOW_NUMBER)) {
		vex_window = { vex::PlatformWindowHandle::X11Handle {
			.window = static_cast<::Window>(SDL_GetNumberProperty(pid, SDL_PROP_WINDOW_X11_WINDOW_NUMBER, {})),
			.display = static_cast<Display*>(
					SDL_GetPointerProperty(pid, SDL_PROP_WINDOW_X11_DISPLAY_POINTER, nullptr)
			),
	} };
	}
	else if (SDL_HasProperty(pid, SDL_PROP_WINDOW_WAYLAND_SURFACE_POINTER)) {
		vex_window = { vex::PlatformWindowHandle::WaylandHandle {
			.window = static_cast<::wl_surface*>(
					SDL_GetPointerProperty(pid, SDL_PROP_WINDOW_WAYLAND_SURFACE_POINTER, nullptr)
			),
			.display = static_cast<::wl_display*>(
					SDL_GetPointerProperty(pid, SDL_PROP_WINDOW_WAYLAND_DISPLAY_POINTER, nullptr)
			) } };
	}
	else {
		fassert(false, "VexRenderer : No supported video driver found");
	}
#elif (_WIN32)
	using NativeWindow = HWND;
	vex_window = { vex::PlatformWindowHandle::WindowsHandle {
		.window = static_cast<NativeWindow>(SDL_GetPointerProperty(pid, SDL_PROP_WINDOW_WIN32_HWND_POINTER, nullptr))
	} };
#elifdef __APPLE__
	// macOS implementation would go here
#endif

	return vex_window;
}

}