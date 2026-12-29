export module feather.volcano_renderer:shadows;

import feather.core;
import :buffer_view;
import feather.rendering;

export namespace feather {

struct RenderContext;
struct RenderLight;

struct ShadowMetadata
{
	Matrix view_proj_matrix;
	Matrix inv_view_proj_matrix;
};

class Shadows
{
public:
	static void draw_shadow_maps(RenderContext& rc, const RenderScene& render_scene);
	static void cache_shadow_map(RenderContext& rc, RenderLight& render_light, u32 light_id);

	BufferView<ShadowMetadata> shadow_buffer;

	static constexpr u32 cascade_count = 4;
};

} //namespace feather