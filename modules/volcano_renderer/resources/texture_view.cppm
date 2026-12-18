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

    vex::TextureBinding GetSRV() const;
    vex::TextureBinding GetSRVChecked() const;

    vex::TextureBinding GetUAV() const;
    vex::TextureBinding GetUAVChecked() const;

    vex::DepthStencilBinding GetDSV() const;
    vex::DepthStencilBinding GetDSVChecked() const;

    vex::RenderTargetBinding GetRTV() const;
    vex::RenderTargetBinding GetRTVChecked() const;
};

inline vex::TextureBinding TextureView::GetSRV() const
{
    fassert(texture.handle.IsValid());
    fassert((texture.desc.usage & vex::TextureUsage::ShaderRead) != 0);
    return { texture, vex::TextureBindingUsage::ShaderRead };
}

inline vex::TextureBinding TextureView::GetSRVChecked() const
{
    if (!texture.handle.IsValid())
    {
        return {};
    }
    return GetSRV();
}

inline vex::TextureBinding TextureView::GetUAV() const
{
    fassert(texture.handle.IsValid());
    fassert((texture.desc.usage & vex::TextureUsage::ShaderReadWrite) != 0);
    return { texture, vex::TextureBindingUsage::ShaderReadWrite };
}

inline vex::TextureBinding TextureView::GetUAVChecked() const
{
    if (!texture.handle.IsValid())
    {
        return {};
    }
    return GetUAV();
}

inline vex::DepthStencilBinding TextureView::GetDSV() const
{
    fassert(texture.handle.IsValid());
    fassert((texture.desc.usage & vex::TextureUsage::DepthStencil) != 0);
    return { texture };
}

inline vex::DepthStencilBinding TextureView::GetDSVChecked() const
{
    if (!texture.handle.IsValid())
    {
        return {};
    }
    return GetDSV();
}

inline vex::RenderTargetBinding TextureView::GetRTV() const
{
    fassert(texture.handle.IsValid());
    fassert((texture.desc.usage & vex::TextureUsage::RenderTarget) != 0);
    return { texture };
}

inline vex::RenderTargetBinding TextureView::GetRTVChecked() const
{
    if (!texture.handle.IsValid())
    {
        return {};
    }
    return GetRTV();
}

