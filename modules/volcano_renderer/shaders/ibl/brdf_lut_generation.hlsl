#include <Vex.hlsli>
#include <ibl/image_based_lighting.hlsli>

struct UniformStruct
{
    uint brdf_lut_handle;
    uint brdf_lut_size;
};

VEX_UNIFORMS(UniformStruct, uniforms);

[numthreads(NUM_THREAD_X, NUM_THREAD_X, 1)]
void generate_brdf_lut(uint3 thread_id : SV_DispatchThreadID)
{
    RWTexture2D<float2> brdf_lut_texture = GetBindlessResource(uniforms.brdf_lut_handle);
    float2 uv = float2(thread_id.xy + 1) / uniforms.brdf_lut_size;
    brdf_lut_texture[thread_id.xy] = IntegrateBRDF(uv.y, uv.x);
}
