#include <Vex.hlsli>
#include <coordinates.hlsli>
#include <samplers.hlsli>

struct Uniforms
{
    uint source_handle; // Equirectangular map
    uint dest_handle; // Cubemap
    uint dest_size;
};

VEX_UNIFORMS(Uniforms, uniforms);

[numthreads(NUM_THREAD_X, NUM_THREAD_X, 6)]
void equirectangular_to_cubemap(uint3 thread_id : SV_DispatchThreadID)
{
    Texture2D<float3> equirectangular_texture = GetBindlessResource(uniforms.source_handle);
    RWTexture2DArray<float3> cubemap_texture = GetBindlessResource(uniforms.dest_handle);

    float3 dir = normalize(CubemapCoordToDirection(thread_id, uniforms.dest_size));

    static const float2 inv_atan = float2(0.1591, 0.3183);
    float2 uv = float2(atan2(dir.z, dir.x), asin(-dir.y));
    uv *= inv_atan;
    uv += 0.5;
    cubemap_texture[thread_id] = equirectangular_texture.Sample(LinearSampler, uv).rgb;
}