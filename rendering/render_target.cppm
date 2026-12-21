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

// DEFAULT is whatever the window targets use, which a blit to a window requires.
enum class RenderTargetFormat : uint8_t {
	DEFAULT,
	RGBA8_UNORM,
	RGBA16_FLOAT
};

struct RenderTargetDesc {
	RenderTargetKind kind = RenderTargetKind::WINDOW;
	uint32_t width = 0;
	uint32_t height = 0;
	bool depth = true;
	RenderTargetFormat color_format = RenderTargetFormat::DEFAULT;
};

// Where a camera looks from and which part of a target it fills; a zero rect fills the whole target.
struct RenderView {
	RID target;
	Transform camera_transform;
	Projection projection;
	Rect2i rect;
};

// Copies a whole texture target, unscaled, to a position in another target after all views are drawn.
struct RenderBlit {
	RID source;
	RID destination;
	uint32_t x = 0;
	uint32_t y = 0;
};

struct ReadbackResult {
	uint32_t width = 0;
	uint32_t height = 0;
	uint32_t row_pitch = 0;
	// Rows are row_pitch bytes apart; empty when the renderer could not read the target.
	std::vector<std::byte> data;
};

// Shared between the requesting thread, which polls, and the render thread, which completes it once.
class ReadbackRequest {
	struct State {
		std::atomic<bool> done { false };
		ReadbackResult result;
	};
	std::shared_ptr<State> _state = std::make_shared<State>();

public:
	bool is_done() const { return _state->done.load(std::memory_order_acquire); }

	// Valid only once is_done() returns true.
	const ReadbackResult& get_result() const { return _state->result; }

	void complete(ReadbackResult result) const {
		_state->result = std::move(result);
		_state->done.store(true, std::memory_order_release);
	}
};

} //namespace feather
