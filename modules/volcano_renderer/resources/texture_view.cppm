export module feather.volcano_renderer:texture_view;

import Vex;
import feather.core;
import :base_types;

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

    vex::TextureBinding get_srv() const;
    vex::TextureBinding get_srv_checked() const;

    vex::TextureBinding get_uav() const;
    vex::TextureBinding get_uav_checked() const;

    vex::DepthStencilBinding get_dsv() const;
    vex::DepthStencilBinding get_dsv_checked() const;

    vex::RenderTargetBinding get_rtv() const;
    vex::RenderTargetBinding get_rtv_checked() const;
};

inline vex::TextureBinding TextureView::get_srv() const
{
    fassert(texture.handle.IsValid());
    fassert((texture.desc.usage & vex::TextureUsage::ShaderRead) != 0);
    return { texture, vex::TextureBindingUsage::ShaderRead };
}

inline vex::TextureBinding TextureView::get_srv_checked() const
{
    if (!texture.handle.IsValid())
    {
        return {};
    }
    return get_srv();
}

inline vex::TextureBinding TextureView::get_uav() const
{
    fassert(texture.handle.IsValid());
    fassert((texture.desc.usage & vex::TextureUsage::ShaderReadWrite) != 0);
    return { texture, vex::TextureBindingUsage::ShaderReadWrite };
}

inline vex::TextureBinding TextureView::get_uav_checked() const
{
    if (!texture.handle.IsValid())
    {
        return {};
    }
    return get_uav();
}

inline vex::DepthStencilBinding TextureView::get_dsv() const
{
    fassert(texture.handle.IsValid());
    fassert((texture.desc.usage & vex::TextureUsage::DepthStencil) != 0);
    return { texture };
}

inline vex::DepthStencilBinding TextureView::get_dsv_checked() const
{
    if (!texture.handle.IsValid())
    {
        return {};
    }
    return get_dsv();
}

inline vex::RenderTargetBinding TextureView::get_rtv() const
{
    fassert(texture.handle.IsValid());
    fassert((texture.desc.usage & vex::TextureUsage::RenderTarget) != 0);
    return { texture };
}

inline vex::RenderTargetBinding TextureView::get_rtv_checked() const
{
    if (!texture.handle.IsValid())
    {
        return {};
    }
    return get_rtv();
}

