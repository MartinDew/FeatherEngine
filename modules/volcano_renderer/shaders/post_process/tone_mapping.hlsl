#include <Vex.hlsli>
#include <post_process/aces.hlsli>

struct UniformStruct
{
    uint working_texture_handle;
};

#define TONEMAPPING_TYPE_NONE 0
#define TONEMAPPING_TYPE_ACES 1

VEX_UNIFORMS(UniformStruct, Uniforms);

static const RWTexture2D<float4> WorkingTexture = GetBindlessResource(Uniforms.working_texture_handle);

[numthreads(8, 8, 1)]
void CSMain(uint3 threadID : SV_DispatchThreadID)
{
    float3 color = WorkingTexture[threadID.xy].rgb;

#if TONEMAPPING_TYPE == TONEMAPPING_TYPE_ACES
    color = ACES_Approx_ToneMapping(color);
#endif
    WorkingTexture[threadID.xy] = float4(color, 1);
}