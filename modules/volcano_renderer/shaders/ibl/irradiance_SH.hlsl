#include <Vex.hlsli>
#include <SH.hlsli>
#include <samplers.hlsli>
#include <constants.hlsli>

struct UniformStruct
{
    uint envMapHandle;
    uint shBufferHandle;
    uint shIndex;
};

VEX_UNIFORMS(UniformStruct, Uniforms);

[numthreads(1, 1, 1)]
void GeneratedIrradianceSH(uint3 threadID : SV_DispatchThreadID)
{
    TextureCube<float3> envMap = GetBindlessResource(Uniforms.envMapHandle);
    RWStructuredBuffer<SH::L2_RGB> shBuffer = GetBindlessResource(Uniforms.shBufferHandle);

    SH::L2_RGB sh = SH::L2_RGB::Zero();

    uint sampleCount = 0u;
    float deltaPhi = TWO_PI / 360.0;
    float deltaTheta = PI / 180.0;
    for (float phi = 0.0; phi < TWO_PI; phi += deltaPhi) {
        for (float theta = 0.0; theta < PI; theta += deltaTheta) {
            // Spherical to World Space in two steps...
            float x = cos(theta) * sin(phi);
            float y = sin(theta) * sin(phi);
            float z = cos(phi);
            float3 dir = float3(x, y, z);
            float3 color = envMap.SampleLevel(LinearSampler, dir, 0);
            sh = SH::Add(sh, SH::ProjectOntoL2_RGB(dir, color));
            sampleCount++;
        }
    }

    shBuffer[Uniforms.shIndex] = SH::Divide(sh, (float)sampleCount * (1.0f / PI));
}