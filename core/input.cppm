export module feather.core:input;

import std.compat;
import :display_events;

export namespace feather {

// Polled keyboard and mouse state, rebuilt by DisplayServer each frame. Main thread only.
class Input {
public:
	struct Point {
		float x = 0;
		float y = 0;
	};

private:
	std::array<bool, std::to_underlying(Key::COUNT)> _keys_down {};
	std::array<bool, std::to_underlying(Key::COUNT)> _keys_pressed {};
	std::array<bool, std::to_underlying(MouseButton::COUNT)> _buttons_down {};
	Point _mouse_position;
	Point _mouse_delta;

public:
	bool is_key_down(Key key) const { return _keys_down[std::to_underlying(key)]; }
	// True only during the frame the key went down.
	bool is_key_just_pressed(Key key) const { return _keys_pressed[std::to_underlying(key)]; }
	bool is_mouse_button_down(MouseButton button) const { return _buttons_down[std::to_underlying(button)]; }
	Point get_mouse_position() const { return _mouse_position; }
	Point get_mouse_delta() const { return _mouse_delta; }

	// Clears what only lasts one frame.
	void begin_frame() {
		_keys_pressed.fill(false);
		_mouse_delta = {};
	}

	void apply(const DisplayEvent& event) {
		if (const auto* key = std::get_if<KeyEvent>(&event)) {
			const size_t index = std::to_underlying(key->key);
			_keys_down[index] = key->pressed;
			_keys_pressed[index] = _keys_pressed[index] || (key->pressed && !key->repeat);
		}
		else if (const auto* button = std::get_if<MouseButtonEvent>(&event)) {
			_buttons_down[std::to_underlying(button->button)] = button->pressed;
			_mouse_position = { button->x, button->y };
		}
		else if (const auto* motion = std::get_if<MouseMotionEvent>(&event)) {
			_mouse_position = { motion->x, motion->y };
			_mouse_delta.x += motion->delta_x;
			_mouse_delta.y += motion->delta_y;
		}
		else if (const auto* focus = std::get_if<WindowFocusChanged>(&event); focus && !focus->focused) {
			// Releases are delivered elsewhere once focus is gone, so nothing may stay held.
			_keys_down.fill(false);
			_buttons_down.fill(false);
		}
	}
};

} //namespace feather
