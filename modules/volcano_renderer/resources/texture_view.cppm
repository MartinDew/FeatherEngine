export module feather.volcano_renderer:texture_view;

import Vex;
import feather.core;
import :base_types;

namespace feather {

class TextureView
{
    vex::Texture texture;
public:
    TextureView() = default;
    TextureView(const vex::Texture& texture)
        : texture{texture}
    {}
    operator vex::Texture() const { return texture; }
    operator bool() const { return texture.handle.IsValid(); }
    vex::Texture& operator*() { return texture; }
    vex::Texture* operator->() { return &texture; }
    const vex::Texture& operator*() const { return texture; }
    const vex::Texture* operator->() const { return &texture; }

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

inline vex::TextureBinding TextureView::get_srv(const vex::TextureSubresource& subresource) const
{
    fassert(is_valid());
    fassert((texture.desc.usage & vex::TextureUsage::ShaderRead) != 0);
    return { .texture = texture, .usage = vex::TextureBindingUsage::ShaderRead, .subresource = subresource };
}

inline vex::TextureBinding TextureView::get_srv_checked(const vex::TextureSubresource& subresource) const
{
    if (!is_valid())
    {
        return {};
    }
    return get_srv(subresource);
}

inline vex::TextureBinding TextureView::get_uav(const vex::TextureSubresource& subresource) const
{
    fassert(is_valid());
    fassert((texture.desc.usage & vex::TextureUsage::ShaderReadWrite) != 0);
    return { .texture = texture, .usage = vex::TextureBindingUsage::ShaderReadWrite, .subresource = subresource };
}

inline vex::TextureBinding TextureView::get_uav_checked(const vex::TextureSubresource& subresource) const
{
    if (!is_valid())
    {
        return {};
    }
    return get_uav(subresource);
}

inline vex::DepthStencilBinding TextureView::get_dsv(u32 first_depth_slice, u32 slice_count, u16 mip) const
{
    fassert(is_valid());
    fassert((texture.desc.usage & vex::TextureUsage::DepthStencil) != 0);
    return { .texture = texture, .mip = mip, .startDepthSlice = first_depth_slice, .depthSliceCount = slice_count };
}

inline vex::DepthStencilBinding TextureView::get_dsv_checked(u32 first_depth_slice, u32 slice_count, u16 mip) const
{
    if (!is_valid())
    {
        return {};
    }
    return get_dsv(mip, first_depth_slice, slice_count);
}

inline vex::RenderTargetBinding TextureView::get_rtv(u32 first_depth_slice, u32 slice_count, u16 mip) const
{
    fassert(is_valid());
    fassert((texture.desc.usage & vex::TextureUsage::RenderTarget) != 0);
    return { .texture = texture, .startDepthSlice = first_depth_slice, .depthSliceCount = slice_count };
}

inline vex::RenderTargetBinding TextureView::get_rtv_checked(u32 first_depth_slice, u32 slice_count, u16 mip) const
{
    if (!is_valid())
    {
        return {};
    }
    return get_rtv(mip, first_depth_slice, slice_count);
}

bool TextureView::is_valid() const
{
	return texture.handle.IsValid();
}

} //namespace feather
