module feather.volcano_renderer;

import Vex;
import :render_context;
import :base_types;

namespace feather
{

void CacheTexture(vex::Graphics& gfx, vex::Texture& outTex, const vex::TextureDesc& desc)
{
	if (outTex.handle != vex::GInvalidTextureHandle
		&& outTex.desc.width == desc.width
		&& outTex.desc.height == desc.height)
	{
		return;
	}

	if (outTex.handle != vex::GInvalidTextureHandle)
	{
		gfx.DestroyTexture(outTex);
	}

	outTex = gfx.CreateTexture(desc);
}

void CacheBuffer(vex::Graphics& gfx, vex::Buffer& outBuffer, const vex::BufferDesc& desc)
{
	if (outBuffer.handle != vex::GInvalidBufferHandle && outBuffer.desc.byteSize == desc.byteSize)
	{
		return;
	}

	if (outBuffer.handle != vex::GInvalidBufferHandle)
	{
		gfx.DestroyBuffer(outBuffer);
	}

	outBuffer = gfx.CreateBuffer(desc);
}

void CacheUploadBuffer(RenderContext& rc, vex::Buffer& outBuffer, const vex::BufferDesc& desc, std::span<const std::byte> bytes) {
	CacheBuffer(rc.gfx, outBuffer, desc);
	rc.ctx.EnqueueDataUpload(outBuffer, bytes);
	rc.ctx.Barrier(outBuffer, vex::RHIBarrierAccess::ShaderRead);
}

void CacheUploadBufferGrowOnly(RenderContext& rc, vex::Buffer& outBuffer, vex::BufferDesc desc, std::span<const std::byte> bytes) {
	desc.byteSize = std::max(desc.byteSize, outBuffer.desc.byteSize);
	CacheBuffer(rc.gfx, outBuffer, desc);
	rc.ctx.EnqueueDataUpload(outBuffer, bytes, vex::BufferRegion{ 0, bytes.size() });
	rc.ctx.Barrier(outBuffer, vex::RHIBarrierAccess::ShaderRead);
}

}