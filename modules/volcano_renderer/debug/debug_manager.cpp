module feather.volcano_renderer;

import :resource_helpers;
import :byte_utils;
import :primitive_draw_interface;

namespace feather
{

primitive_draw_interface::GeometrySource DebugManager::GetDebugLinesGeometrySource() const {
	return {
		.indexBuffer = { .buffer = *_lines_index_buffer },
		.inputAssembly = { .topology = vex::InputTopology::LineList },
	};
}

DebugManager::DebugManager()
{
}

void DebugManager::add_debug_line(const Vector3& p1, const Vector3& p2, const DrawParam& data)
{
    Matrix modelMatrix = data.transform.to_matrix_no_scale();
    _line_vertices.push_back({
        modelMatrix.transform_point(p1), data.color
    });
    _line_indices.push_back(_line_vertices.size() - 1);
    _line_vertices.push_back({
		modelMatrix.transform_point(p2), data.color
    });
    _line_indices.push_back(_line_vertices.size() - 1);
}

void DebugManager::add_debug_box(const Vector3& center, const Vector3& extents, const DrawParam& data)
{
    const Vector3 p1 = center + extents * Vector3{ 1, 1, -1 };
    const Vector3 p2 = center + extents * Vector3{ -1, 1, -1 };
    const Vector3 p3 = center + extents * Vector3{ -1, -1, -1 };
    const Vector3 p4 = center + extents * Vector3{ 1, -1, -1 };

    const Vector3 p5 = center + extents * Vector3{ 1, 1, 1 };
    const Vector3 p6 = center + extents * Vector3{ -1, 1, 1 };
    const Vector3 p7 = center + extents * Vector3{ -1, -1, 1 };
    const Vector3 p8 = center + extents * Vector3{ 1, -1, 1 };

    add_debug_line(p1, p2, data);
    add_debug_line(p2, p3, data);
    add_debug_line(p3, p4, data);
    add_debug_line(p4, p1, data);

    add_debug_line(p5, p6, data);
    add_debug_line(p6, p7, data);
    add_debug_line(p7, p8, data);
    add_debug_line(p8, p5, data);

    add_debug_line(p1, p5, data);
    add_debug_line(p2, p6, data);
    add_debug_line(p3, p7, data);
    add_debug_line(p4, p8, data);
}

void DebugManager::add_debug_marker(const Vector3& center, float extent, const Color& color)
{
    add_debug_line(center - Vector3::left * extent, center + Vector3::left * extent, { .color = color });
    add_debug_line(center - Vector3::up * extent, center + Vector3::up * extent, { .color = color });
    add_debug_line(center - Vector3::forward * extent, center + Vector3::forward * extent, { .color = color });
}

void DebugManager::draw(RenderContext& rc)
{
    if (!_line_vertices.empty() && !_line_indices.empty())
    {
        buffer_helpers::cache_upload_buffer_grow_only(rc, *_lines_vertex_buffer, vex::BufferDesc::CreateVertexBufferDesc("DebugLinesVertexBuffer", byte_utils::size_of(_line_vertices)), byte_utils::as_bytes(_line_vertices));
        buffer_helpers::cache_upload_buffer_grow_only(rc, *_lines_index_buffer, vex::BufferDesc::CreateIndexBufferDesc("DebugLinesIndexBuffer", byte_utils::size_of(_line_indices)), byte_utils::as_bytes(_line_indices));

        struct Uniforms
        {
            vex::BindlessHandle vertexBuffer;
            vex::BindlessHandle viewBuffer;
        } uniforms{
            .vertexBuffer = rc.gfx.GetBindlessHandle(_lines_vertex_buffer.get_srv()),
            .viewBuffer = rc.gfx.GetBindlessHandle(rc.r.view_buffer.get_cbv())
        };

        vex::DepthStencilState debugLineState = primitive_draw_interface::OpaqueDepthStencilState;
        debugLineState.depthWriteEnabled = false;

        primitive_draw_interface::draw_mesh(rc,
            { { rc.r.scene_color.get_rtv() } },
            rc.r.scene_depth.get_dsv(),
            GetDebugLinesGeometrySource(),
            vex::ShaderKey{
                .filepath = FileSystem::get()->to_disk_path("engine://shaders/debug/debug_line.hlsl").string(),
                .entryPoint = "VSMain",
                .type = vex::ShaderType::VertexShader,
            },
            primitive_draw_interface::ElementRange(0, _line_indices.size()),
            vex::ShaderKey{
                .filepath = FileSystem::get()->to_disk_path("engine://shaders/debug/debug_lines.hlsl").string(),
                .entryPoint = "PSMain",
                .type = vex::ShaderType::PixelShader,
            },
            {
                .cullMode = vex::CullMode::None,
            },
            debugLineState,
            {
                .attachments = {
                    vex::ColorBlendState::ColorBlendAttachment{
                        .blendEnabled = true,
                        .srcColorBlendFactor = vex::BlendFactor::SrcAlpha,
                        .dstColorBlendFactor = vex::BlendFactor::OneMinusSrcAlpha,
                    }
                }
            },
            vex::ConstantBinding{uniforms},
            {}
        );
    }
    _line_indices.clear();
    _line_vertices.clear();
}

}