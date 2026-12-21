#include <Vex.hlsli>

struct UniformStruct
{
    uint outputTextureHandle;
    uint RTextureHandle;
    uint GTextureHandle;
    uint BTextureHandle;
    uint ATextureHandle;
    uint channels; // packed 8bits per channels

    float4 defaults;
};

VEX_UNIFORMS(UniformStruct, Uniforms);

static const RWTexture2D<float4> OutputTexture = GetBindlessResource(Uniforms.outputTextureHandle);

[numthreads(8, 8, 1)]
void CSMain(uint3 dtid : SV_DispatchThreadID)
{
    float4 outColor = Uniforms.defaults;

    if (Uniforms.RTextureHandle != GInvalidBindlessHandle)
    {
        Texture2D RTexture = GetBindlessResource(Uniforms.RTextureHandle);
        uint channel = (Uniforms.channels >> 24) & 0xFF;
        outColor.r = RTexture.Load(uint3(dtid.xy, 0))[channel];
    }

    if (Uniforms.GTextureHandle != GInvalidBindlessHandle)
    {
        Texture2D GTexture = GetBindlessResource(Uniforms.GTextureHandle);
        uint channel = (Uniforms.channels >> 16) & 0xFF;
        outColor.g = GTexture.Load(uint3(dtid.xy, 0))[channel];
    }

    if (Uniforms.BTextureHandle != GInvalidBindlessHandle)
    {
        Texture2D BTexture = GetBindlessResource(Uniforms.BTextureHandle);
        uint channel = (Uniforms.channels >> 8) & 0xFF;
        outColor.b = BTexture.Load(uint3(dtid.xy, 0))[channel];
    }

    if (Uniforms.ATextureHandle != GInvalidBindlessHandle)
    {
        Texture2D ATexture = GetBindlessResource(Uniforms.ATextureHandle);
        uint channel = (Uniforms.channels >> 0) & 0xFF;
        outColor.a = ATexture.Load(uint3(dtid.xy, 0))[channel];
    }

    OutputTexture[dtid.xy] = outColor;
}