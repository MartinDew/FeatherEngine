export module feather.volcano_renderer:texture_view;

import std;
import Vex;
import feather.core;
import :base_types;

namespace feather {

template<class TextureType>
concept is_vex_texture = std::is_same_v<TextureType, vex::Texture> || std::is_same_v<TextureType, vex::UniqueTexture>;

template<class TextureType>
	requires is_vex_texture<TextureType>
class TextureViewBase
{
    TextureType texture;

	const vex::Texture& get_texture() const;
	vex::Texture& get_texture();
public:
    TextureViewBase() = default;
    TextureViewBase(const TextureType& texture)
        : texture{texture}
    {}
    operator TextureType() const { return texture; }
    operator bool() const { return is_valid(); }
    TextureType& operator*() { return texture; }
    TextureType* operator->() { return &texture; }
    const TextureType& operator*() const { return texture; }
    const TextureType* operator->() const { return &texture; }

    vex::TextureBinding get_srv(const vex::TextureSubresource& subresource = {}) const;
    vex::TextureBinding get_srv_checked(const vex::TextureSubresource& subresource = {}) const;

    vex::TextureBinding get_uav(const vex::TextureSubresource& subresource = {}) const;
    vex::TextureBinding get_uav_checked(const vex::TextureSubresource& subresource = {}) const;

    vex::DepthStencilBinding get_dsv(u32 first_depth_slice = 0, u32 slice_count = 1, u16 mip = 0) const;
    vex::DepthStencilBinding get_dsv_checked(u32 first_depth_slice = 0, u32 slice_count = 1, u16 mip = 0) const;

    vex::RenderTargetBinding get_rtv(u32 first_depth_slice = 0, u32 slice_count = 1, u16 mip = 0) const;
    vex::RenderTargetBinding get_rtv_checked(u32 first_depth_slice = 0, u32 slice_count = 1, u16 mip = 0) const;

	bool is_valid() const;
};

template <class TextureType>
	requires is_vex_texture<TextureType>
const vex::Texture& TextureViewBase<TextureType>::get_texture() const
{
	if constexpr (std::is_same_v<TextureType, vex::Texture>)
		return texture;
	else
		return texture.Get();
}

template <class TextureType>
	requires is_vex_texture<TextureType>
vex::Texture& TextureViewBase<TextureType>::get_texture()
{
	if constexpr (std::is_same_v<TextureType, vex::Texture>)
		return texture;
	else
		return const_cast<vex::Texture&>(const_cast<const vex::UniqueTexture&>(texture).Get());
}

template <class TextureType>
	requires is_vex_texture<TextureType>
vex::TextureBinding TextureViewBase<TextureType>::get_srv(const vex::TextureSubresource& subresource) const
{
    fassert(is_valid());
    fassert((get_texture().desc.usage & vex::TextureUsage::ShaderRead) != 0);
    return { .texture = get_texture(), .usage = vex::TextureBindingUsage::ShaderRead, .subresource = subresource };
}

template<class TextureType>
	requires is_vex_texture<TextureType>
vex::TextureBinding TextureViewBase<TextureType>::get_srv_checked(const vex::TextureSubresource& subresource) const
{
    if (!is_valid())
    {
        return {};
    }
    return get_srv(subresource);
}

template<class TextureType>
	requires is_vex_texture<TextureType>
vex::TextureBinding TextureViewBase<TextureType>::get_uav(const vex::TextureSubresource& subresource) const
{
    fassert(is_valid());
    fassert((get_texture().desc.usage & vex::TextureUsage::ShaderReadWrite) != 0);
    return { .texture = get_texture(), .usage = vex::TextureBindingUsage::ShaderReadWrite, .subresource = subresource };
}

template<class TextureType>
	requires is_vex_texture<TextureType>
vex::TextureBinding TextureViewBase<TextureType>::get_uav_checked(const vex::TextureSubresource& subresource) const
{
    if (!is_valid())
    {
        return {};
    }
    return get_uav(subresource);
}

template<class TextureType>
	requires is_vex_texture<TextureType>
vex::DepthStencilBinding TextureViewBase<TextureType>::get_dsv(u32 first_depth_slice, u32 slice_count, u16 mip) const
{
    fassert(is_valid());
    fassert((get_texture().desc.usage & vex::TextureUsage::DepthStencil) != 0);
    return { .texture = get_texture(), .mip = mip, .startDepthSlice = first_depth_slice, .depthSliceCount = slice_count };
}

template<class TextureType>
	requires is_vex_texture<TextureType>
vex::DepthStencilBinding TextureViewBase<TextureType>::get_dsv_checked(u32 first_depth_slice, u32 slice_count, u16 mip) const
{
    if (!is_valid())
    {
        return {};
    }
    return get_dsv(mip, first_depth_slice, slice_count);
}

template<class TextureType>
	requires is_vex_texture<TextureType>
vex::RenderTargetBinding TextureViewBase<TextureType>::get_rtv(u32 first_depth_slice, u32 slice_count, u16 mip) const
{
    fassert(is_valid());
    fassert((get_texture().desc.usage & vex::TextureUsage::RenderTarget) != 0);
    return { .texture = get_texture(), .startDepthSlice = first_depth_slice, .depthSliceCount = slice_count };
}

template<class TextureType>
	requires is_vex_texture<TextureType>
vex::RenderTargetBinding TextureViewBase<TextureType>::get_rtv_checked(u32 first_depth_slice, u32 slice_count, u16 mip) const
{
    if (!is_valid())
    {
        return {};
    }
    return get_rtv(mip, first_depth_slice, slice_count);
}

template<class TextureType>
	requires is_vex_texture<TextureType>
bool TextureViewBase<TextureType>::is_valid() const
{
	return get_texture().handle.IsValid();
}

using UniqueTextureView = TextureViewBase<vex::UniqueTexture>;
using TextureView = TextureViewBase<vex::Texture>;

} //namespace feather
