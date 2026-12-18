export module feather.volcano_renderer:resource_helpers;

import Vex;
import std;
import :base_types;

export namespace feather
{

struct RenderContext;

void CacheTexture(vex::Graphics& gfx, vex::Texture& outTex, const vex::TextureDesc& desc);
void CacheBuffer(vex::Graphics& gfx, vex::Buffer& outBuffer, const vex::BufferDesc& desc);

void CacheUploadBuffer(RenderContext& rc, vex::Buffer& outBuffer, const vex::BufferDesc& desc, std::span<const std::byte> bytes);
void CacheUploadBufferGrowOnly(RenderContext& rc, vex::Buffer& outBuffer, vex::BufferDesc desc, std::span<const std::byte> bytes);

}


