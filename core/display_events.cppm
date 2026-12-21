export module feather.core:display_events;

import std.compat;
import feather.framework;

export namespace feather {

// SDL's window id; zero is invalid in both.
struct WindowID {
	uint32_t id = 0;

	bool is_valid() const { return id != 0; }
	bool operator==(const WindowID&) const = default;
};

enum class Key : uint8_t {
	UNKNOWN,
	A,
	B,
	C,
	D,
	E,
	F,
	G,
	H,
	I,
	J,
	K,
	L,
	M,
	N,
	O,
	P,
	Q,
	R,
	S,
	T,
	U,
	V,
	W,
	X,
	Y,
	Z,
	NUM_0,
	NUM_1,
	NUM_2,
	NUM_3,
	NUM_4,
	NUM_5,
	NUM_6,
	NUM_7,
	NUM_8,
	NUM_9,
	F1,
	F2,
	F3,
	F4,
	F5,
	F6,
	F7,
	F8,
	F9,
	F10,
	F11,
	F12,
	UP,
	DOWN,
	LEFT,
	RIGHT,
	SPACE,
	ENTER,
	ESCAPE,
	TAB,
	BACKSPACE,
	DELETE_KEY,
	LEFT_SHIFT,
	RIGHT_SHIFT,
	LEFT_CTRL,
	RIGHT_CTRL,
	LEFT_ALT,
	RIGHT_ALT,
	COUNT
};

enum class MouseButton : uint8_t {
	LEFT,
	MIDDLE,
	RIGHT,
	X1,
	X2,
	COUNT
};

struct WindowResized {
	WindowID window;
	int width = 0;
	int height = 0;
};

struct WindowCloseRequested {
	WindowID window;
};

struct WindowFocusChanged {
	WindowID window;
	bool focused = false;
};

struct KeyEvent {
	WindowID window;
	Key key = Key::UNKNOWN;
	bool pressed = false;
	bool repeat = false;
};

struct MouseButtonEvent {
	WindowID window;
	MouseButton button = MouseButton::LEFT;
	bool pressed = false;
	float x = 0;
	float y = 0;
};

struct MouseMotionEvent {
	WindowID window;
	float x = 0;
	float y = 0;
	float delta_x = 0;
	float delta_y = 0;
};

struct MouseWheelEvent {
	WindowID window;
	float x = 0;
	float y = 0;
};

// The whole application was asked to quit, as opposed to one window.
struct QuitRequested {};

using DisplayEvent = std::variant<
		WindowResized,
		WindowCloseRequested,
		WindowFocusChanged,
		KeyEvent,
		MouseButtonEvent,
		MouseMotionEvent,
		MouseWheelEvent,
		QuitRequested>;

// Invalid for events that belong to no window.
inline WindowID get_window_id(const DisplayEvent& event) {
	return std::visit(
			[](const auto& value) {
				if constexpr (requires { value.window; })
					return value.window;
				else
					return WindowID {};
			},
			event
	);
}

} //namespace feather
