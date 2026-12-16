export module feather.rendering:render_target;

import std.compat;
import feather.framework;
import feather.math;

export namespace feather {

// WINDOW targets present to an OS window; TEXTURE targets are sampleable and never present.
enum class RenderTargetKind : uint8_t {
	WINDOW,
	TEXTURE
};

struct RenderTargetDesc {
	RenderTargetKind kind = RenderTargetKind::WINDOW;
	uint32_t width = 0;
	uint32_t height = 0;
	bool depth = true;
};

// Where a camera looks from and which part of a target it fills; a zero rect fills the whole target.
struct RenderView {
	RID target;
	Transform camera_transform;
	Projection projection;
	Rect2i rect;
};

} //namespace feather
