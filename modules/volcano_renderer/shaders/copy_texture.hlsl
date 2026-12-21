#include <Vex.hlsli>

struct UniformStruct
{
    uint srcTextureHandle;
    uint dstTextureHandle;
};

VEX_UNIFORMS(UniformStruct, Uniforms);

static const Texture2D<float4> SrcTexture = GetBindlessResource(Uniforms.srcTextureHandle);
static const RWTexture2D<float4> DstTexture = GetBindlessResource(Uniforms.dstTextureHandle);

[numthreads(8, 8, 1)]
void copy_texture(uint3 threadID : SV_DispatchThreadID)
{
    DstTexture[threadID.xy] = SrcTexture[threadID.xy];
}