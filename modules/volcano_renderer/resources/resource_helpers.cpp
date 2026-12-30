module;

#include <VexMacros.h>

module feather.volcano_renderer;

import Vex;
import :render_context;
import :base_types;
import :compute_utils;
import :byte_utils;
import :feather_compat;
import :resource_helpers;

namespace feather
{

namespace buffer_helpers {

void cache_buffer(vex::Graphics& gfx, vex::Buffer& out_buffer, const vex::BufferDesc& desc)
{
	if (out_buffer.handle != vex::GInvalidBufferHandle)
	{
		if (out_buffer.desc == desc)
			return;

		gfx.DestroyBuffer(out_buffer);
	}

	out_buffer = gfx.CreateBuffer(desc);
}

void cache_upload_buffer(RenderContext& rc, vex::Buffer& outBuffer, const vex::BufferDesc& desc, std::span<const std::byte> bytes) {
	cache_buffer(rc.gfx, outBuffer, desc);
	rc.ctx.EnqueueDataUpload(outBuffer, bytes);
	rc.ctx.Barrier(outBuffer, vex::RHIBarrierAccess::MemoryRead);
}

void cache_upload_buffer_grow_only(RenderContext& rc, vex::Buffer& outBuffer, vex::BufferDesc desc, std::span<const std::byte> bytes) {
	desc.byteSize = std::max(desc.byteSize, outBuffer.desc.byteSize);
	cache_buffer(rc.gfx, outBuffer, desc);
	rc.ctx.EnqueueDataUpload(outBuffer, bytes, vex::BufferRegion{ 0, bytes.size() });
	rc.ctx.Barrier(outBuffer, vex::RHIBarrierAccess::MemoryRead);
}

}

namespace texture_helpers {

void cache_texture(vex::Graphics& gfx, vex::Texture& out_tex, const vex::TextureDesc& desc)
{
	if (out_tex.handle != vex::GInvalidTextureHandle)
	{
		if (out_tex.desc == desc)
			return;

		gfx.DestroyTexture(out_tex);
	}

	out_tex = gfx.CreateTexture(desc);
}

void cache_texture(vex::Graphics& gfx, vex::UniqueTexture& out_tex, const vex::TextureDesc& desc)
{
	if (out_tex->handle != vex::GInvalidTextureHandle && out_tex->desc == desc)
	{
		return;
	}

	out_tex = vex::UniqueTexture{ gfx, gfx.CreateTexture(desc) };
}

vex::Texture combine_texture_to_arm(RenderContext& rc, std::string_view name,
    const TextureChannelBinding& r_binding,
    const TextureChannelBinding& g_binding,
    const TextureChannelBinding& b_binding,
    const TextureChannelBinding& a_binding)
{
    VEX_GPU_SCOPED_EVENT(rc.ctx, "ARM texture combine")

    const auto& [r_texture, r_channel, r_default] = r_binding;
    const auto& [g_texture, g_channel, g_default] = g_binding;
    const auto& [b_texture, b_channel, b_default] = b_binding;
    const auto& [a_texture, a_channel, a_default] = a_binding;

    struct MergeTextureUniforms
    {
        vex::BindlessHandle output_texture_handle;
        vex::BindlessHandle r_texture_handle = vex::GInvalidBindlessHandle;
        vex::BindlessHandle g_texture_handle = vex::GInvalidBindlessHandle;
        vex::BindlessHandle b_texture_handle = vex::GInvalidBindlessHandle;
        vex::BindlessHandle a_texture_handle = vex::GInvalidBindlessHandle;
        u32 channel_mask = 0;
        Color default_color;
    } uniforms;

    uniforms.default_color = Color{ r_default, g_default, b_default, a_default };

    u32 width = 0, height = 0;
    auto register_texture_channel = [&rc, &width, &height](const vex::Texture& texture, vex::BindlessHandle& texture_handle, u32& channel_mask, u32 channel_value, u32 channel_offset)
    {
        if (texture.handle.IsValid())
        {
            texture_handle = rc.gfx.GetBindlessHandle({ texture, vex::TextureBindingUsage::ShaderRead });
            channel_mask |= (channel_value & 0xFF) << channel_offset;

            if (width == 0)
                width = texture.desc.width;
            else
                VEX_ASSERT(width == texture.desc.width);

            if (height == 0)
                height = texture.desc.height;
            else
                VEX_ASSERT(height == texture.desc.height);
        }
    };

    register_texture_channel(r_texture, uniforms.r_texture_handle, uniforms.channel_mask, r_channel, 24);
    register_texture_channel(g_texture, uniforms.g_texture_handle, uniforms.channel_mask, g_channel, 16);
    register_texture_channel(b_texture, uniforms.b_texture_handle, uniforms.channel_mask, b_channel, 8);
    register_texture_channel(a_texture, uniforms.a_texture_handle, uniforms.channel_mask, a_channel, 0);

    vex::Texture output_texture = rc.gfx.CreateTexture(vex::TextureDesc::CreateTexture2DDesc(std::string(name), vex::TextureFormat::RGBA8_UNORM, width, height));

    vex::TextureBinding output_texture_binding{ output_texture, vex::TextureBindingUsage::ShaderRead };
    uniforms.output_texture_handle = rc.gfx.GetBindlessHandle(output_texture_binding);

    rc.ctx.Dispatch(
        rc.sc.GetShaderView(vex::ShaderKey{
            .filepath = FileSystem::get()->to_disk_path("engine://shaders/merge_textures.cs.hlsl").string(),
            .entryPoint = "CSMain",
            .type = vex::ShaderType::ComputeShader
        }),
        vex::ConstantBinding(uniforms),
        { output_texture_binding },
        get_dispatch_from_texture_size({ width, height, 1 }, { 8, 8, 1 })
    );

    return output_texture;
}

vex::Texture create_cubemap_from_texture(RenderContext& rc, std::string_view name, const Texture& texture, bool generate_mips, bool writeable)
{
    static constexpr int nb_of_faces_to_a_cube = 6;
    static constexpr int nb_faces_on_width = 4;

	const vex::TextureFormat format = feather_compat::to_vex_format(texture.get_format());
    const u32 face_size = texture.get_width() / nb_faces_on_width;

    const u32 face_side_byte_size = face_size * vex::TextureUtil::GetPixelByteSizeFromFormat(format);
    const u32 face_area_byte_size = face_size * face_side_byte_size;
    const u32 face_row_byte_size = face_area_byte_size * nb_faces_on_width;
    const u32 row_byte_size = face_size * nb_faces_on_width * vex::TextureUtil::GetPixelByteSizeFromFormat(format);

    std::vector<u8> cubemap_data(face_area_byte_size * nb_of_faces_to_a_cube);

    static auto read_face = [&](int face, int x, int y) {
        const int destination_byte_offset = face * face_area_byte_size;
        const u32 inital_read_position = face_row_byte_size * y + face_side_byte_size * x;

        for (u32 row_i = 0; row_i < face_size; ++row_i)
        {
            std::copy_n(
                texture.get_pixel_data().data() + inital_read_position + row_i * row_byte_size,
                face_side_byte_size,
                &cubemap_data[destination_byte_offset + row_i * face_side_byte_size]
            );
        }
    };

    read_face(0, 2, 1); // +x
    read_face(1, 0, 1); // -x
    read_face(2, 1, 0); // +y
    read_face(3, 1, 2); // -y
    read_face(4, 1, 1); // +z
    read_face(5, 3, 1); // -z

    vex::Flags<vex::TextureUsage> usage = vex::TextureUsage::ShaderRead;
    if (generate_mips || writeable)
    {
        usage |= vex::TextureUsage::ShaderReadWrite;
    }

    vex::Texture cubemap = rc.gfx.CreateTexture(vex::TextureDesc::CreateTextureCubeDesc(
        std::string(name),
        feather_compat::to_vex_format(texture.get_format()),
        face_size, 1,
        usage
    ));

    rc.ctx.EnqueueDataUpload(cubemap, byte_utils::as_bytes(cubemap_data));

    if (generate_mips)
    {
        VEX_GPU_SCOPED_EVENT(rc.ctx, "Generate Mips")
        rc.ctx.GenerateMips({ cubemap });
    }

    return cubemap;
}

void shader_texture_copy(RenderContext& rc, const vex::Texture& src, const vex::Texture& dest)
{
    vex::TextureBinding dest_binding{ .texture = dest, .usage = vex::TextureBindingUsage::ShaderReadWrite };
    vex::TextureBinding src_binding{ .texture = src, .usage = vex::TextureBindingUsage::ShaderRead };
    vex::BindlessHandle handles[] {
        rc.gfx.GetBindlessHandle(src_binding),
        rc.gfx.GetBindlessHandle(dest_binding),
    };

    rc.ctx.Dispatch(
        rc.sc.GetShaderView(vex::ShaderKey{
            .filepath = FileSystem::get()->to_disk_path("engine://shaders/copy_texture.hlsl").string(),
            .entryPoint = "copy_texture",
            .type = vex::ShaderType::ComputeShader
        }),
        vex::ConstantBinding(handles),
        { src_binding, dest_binding },
        get_dispatch_from_texture_size({ dest.desc.width, dest.desc.height, 1 }, { 8, 8, 1 })
    );
}

vex::Texture render_equirectangular_to_cubemap(RenderContext& rc, const vex::Texture& equirectangular_texture, u32 size)
{
    auto all_mips = 1 + std::floor(std::log2(size));

    vex::Texture environment_map = rc.gfx.CreateTexture(vex::TextureDesc::CreateTextureCubeDesc(
        "EnvironmentMap",
        vex::TextureFormat::RG11B10_FLOAT,
        size, all_mips,
        vex::TextureUsage::ShaderRead | vex::TextureUsage::ShaderReadWrite
    ));

    vex::TextureBinding src_binding{ equirectangular_texture, vex::TextureBindingUsage::ShaderRead };
    vex::TextureBinding dest_binding{ environment_map, vex::TextureBindingUsage::ShaderReadWrite };

    struct ShaderUniforms
    {
        vex::BindlessHandle source_handle = rc.gfx.GetBindlessHandle(src_binding);
        vex::BindlessHandle dest_handle = rc.gfx.GetBindlessHandle(dest_binding);
        u32 tex_size = size;
    } uniforms{};

    std::array<u32, 3> thread_per_group{ 8, 8, 6 };

    rc.ctx.Dispatch(
        rc.sc.GetShaderView({
            .filepath = FileSystem::get()->to_disk_path("engine://shaders/equirectangular_to_cubemap.hlsl").string(),
            .entryPoint = "equirectangular_to_cubemap",
            .type = vex::ShaderType::ComputeShader,
            .defines = {
                { "NUM_THREAD_X", std::to_string(thread_per_group[0])},
                { "NUM_THREAD_Y", std::to_string(thread_per_group[1])},
            }
        }),
        vex::ConstantBinding(uniforms),
        { src_binding, dest_binding },
        get_dispatch_from_texture_size({ size, size, 6 }, thread_per_group)
    );

    return environment_map;
}

vex::Texture create_and_upload_texture(RenderContext& rc, const std::string_view name, const Texture& texture, bool generate_mips, bool writeable)
{
    vex::Flags usage = vex::TextureUsage::ShaderRead;
    if (generate_mips || writeable)
    {
        usage |= vex::TextureUsage::ShaderReadWrite;
    }

    vex::Texture newTexture = rc.gfx.CreateTexture(vex::TextureDesc::CreateTexture2DDesc(
        std::string(name),
        feather_compat::to_vex_format(texture.get_format()),
        texture.get_width(), texture.get_height(),
        generate_mips ? vex::ByteUtil::ComputeMipCount({texture.get_width(), texture.get_height(), 1}) : 1,
        usage
    ));

    rc.ctx.EnqueueDataUpload(newTexture, byte_utils::as_bytes(texture.get_pixel_data()), vex::TextureRegion::SingleMip(0));

    if (generate_mips)
    {
        VEX_GPU_SCOPED_EVENT(rc.ctx, "Generate Mips")
        rc.ctx.GenerateMips({ .texture = newTexture, .isSRGB = false });
    }

    return newTexture;
}

}

}