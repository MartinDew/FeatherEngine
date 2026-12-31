export module feather.volcano_renderer:debug_manager;

import feather.math;
import :base_types;
import :render_context;
import :buffer_view;
import :primitive_draw_interface;

namespace feather {

struct DebugVertex
{
	Vector3 position;
	Color color;
};

export class DebugManager : public Singleton<DebugManager>
{
public:
	struct DrawParam
	{
		Transform transform;
		Color color;
	};
private:
	std::vector<DebugVertex> _line_vertices;
	std::vector<u32> _line_indices;

	BufferView<DebugVertex> _lines_vertex_buffer;
	BufferView<u32> _lines_index_buffer;

	primitive_draw_interface::GeometrySource GetDebugLinesGeometrySource() const;
public:
	DebugManager();

	void add_debug_line(const Vector3& p1, const Vector3& p2, const DrawParam& data = { .color = Color::red });
	void add_debug_box(const Vector3& center, const Vector3& extent, const DrawParam& data = { .color = Color::red });
	void add_debug_marker(const Vector3& center, float extent = 0.1f, const Color& color = Color::red);

	void draw(RenderContext& rc);
};

}

