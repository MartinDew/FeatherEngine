export module feather.volcano_renderer:shadows;

import feather.core;
import :buffer_view;
import :texture_view;
import feather.rendering;

export namespace feather {

struct RenderContext;
struct RenderLight;



class Shadows
{
	Projection _camera_projection;
	Transform _camera_transform;

	void _register_point_lights(RenderContext& rc, std::span<RenderLight*> lights);
	void _update_directional_lights(RenderContext& rc, std::span<RenderLight*> lights);
	void _register_spot_lights(RenderContext& rc, std::span<RenderLight*> lights);

	void _draw_entities_shadow(RenderContext& rc, const RenderScene& render_scene, const vex::DepthStencilBinding& dsv, const Matrix& view_proj_matrix);
public:
	static constexpr u32 cascade_count = 4;

	void draw_shadow_maps(RenderContext& rc, const RenderScene& render_scene);

	void register_lights(RenderContext& rc, std::span<RenderLight*> lights);

	struct ShadowProjection {
		Matrix view_proj_matrix;
		Matrix inv_view_proj_matrix;
	};

	struct PointShadowData
	{
		UniqueTextureView shadow_map;
		std::array<ShadowProjection, 6> faces;

		struct GPU {
			vex::BindlessHandle shadow_map;
			std::array<ShadowProjection, 6> faces;
		};
	};
	BufferView<PointShadowData::GPU> point_shadow_buffer;
	std::vector<PointShadowData> point_shadows;

	struct CascadeData
	{
		Matrix view_proj_matrix;
		float start_distance;
		float end_distance;
	};

	struct DirectionalShadowData
	{
		UniqueTextureView shadow_map;
		std::array<CascadeData, cascade_count> cascades;
		float max_range;

		struct GPU{
			vex::BindlessHandle shadow_map;
			std::array<CascadeData, cascade_count> cascades;
			Vector3 view_pos;
			Vector3 view_direction;
		};
	};
	BufferView<DirectionalShadowData::GPU> directional_shadow_buffer;
	std::vector<DirectionalShadowData> directional_shadows;

	struct SpotShadowData
	{
		UniqueTextureView shadow_map;
		ShadowProjection projection;

		struct GPU {
			vex::BindlessHandle shadow_map;
			ShadowProjection projection;
		};
	};
	BufferView<SpotShadowData::GPU> spot_shadow_buffer;
	std::vector<SpotShadowData> spot_shadows;
};

} //namespace feather