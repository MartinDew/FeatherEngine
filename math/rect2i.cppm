export module feather.math:rect2i;

import std.compat;

export namespace feather {

// A zero size means "the whole target", resolved by whoever owns the target.
struct Rect2i {
	int32_t x = 0;
	int32_t y = 0;
	int32_t width = 0;
	int32_t height = 0;

	constexpr bool is_full() const { return width == 0 || height == 0; }
	constexpr bool operator==(const Rect2i&) const = default;
};

} //namespace feather
