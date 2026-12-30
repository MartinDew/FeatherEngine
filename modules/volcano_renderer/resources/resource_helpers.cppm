export module feather.volcano_renderer:resource_helpers;

import std;
import Vex;
import :base_types;
import feather.resources;

export namespace feather
{

struct RenderContext;

namespace buffer_helpers
{
	void cache_buffer(vex::Graphics& gfx, vex::Buffer& out_buffer, const vex::BufferDesc& desc);
	void cache_upload_buffer(RenderContext& rc, vex::Buffer& outBuffer, const vex::BufferDesc& desc, std::span<const std::byte> bytes);
	void cache_upload_buffer_grow_only(RenderContext& rc, vex::Buffer& outBuffer, vex::BufferDesc desc, std::span<const std::byte> bytes);
};

namespace texture_helpers
{
	struct TextureChannelBinding
	{
		vex::Texture texture{};
		u8 channel = 0;
		float defaultValue{};
	};

	void cache_texture(vex::Graphics& gfx, vex::Texture& out_tex, const vex::TextureDesc& desc);
	void cache_texture(vex::Graphics& gfx, vex::UniqueTexture& out_tex, const vex::TextureDesc& desc);

	vex::Texture create_and_upload_texture(RenderContext& ctx, std::string_view name, const Texture& texture, bool generateMips = false, bool writeable = false);
	vex::Texture combine_texture_to_arm(
		RenderContext& rc, std::string_view name,
		const TextureChannelBinding& r_binding,
		const TextureChannelBinding& g_binding,
		const TextureChannelBinding& b_binding,
		const TextureChannelBinding& a_binding);

	vex::Texture create_cubemap_from_texture(RenderContext& rc, std::string_view name, const Texture& cubemapTexture, bool generateMips = false, bool writeable = false);

	void shader_texture_copy(RenderContext& rc, const vex::Texture& src, const vex::Texture& dest);

	vex::Texture render_equirectangular_to_cubemap(RenderContext &rc, const vex::Texture& equirectangular_texture, u32 size);
};

}


