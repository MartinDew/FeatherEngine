#include <Vex.hlsli>
#include <ibl/image_based_lighting.hlsli>
#include <coordinates.hlsli>
#include <constants.hlsli>
#include <SH.hlsli>

struct UniformStruct
{
    uint envMapHandle;
    uint irradianceMapHandle;
    uint irradianceMapSize;
};

VEX_UNIFORMS(UniformStruct, Uniforms);

[numthreads(NUM_THREAD_X, NUM_THREAD_X, 6)]
void GeneratedIrradianceMap(uint3 threadID : SV_DispatchThreadID)
{
    RWTexture2DArray<float3> irradianceMap = GetBindlessResource(Uniforms.irradianceMapHandle);
    TextureCube<float3> envMap = GetBindlessResource(Uniforms.envMapHandle);

    float3 N = normalize(CubemapCoordToDirection(threadID, Uniforms.irradianceMapSize));

    static const float3 Ups[6] = {
        float3(0, 1, 0),
        float3(0, 1, 0),
        float3(0, 0, 1),
        float3(0, 0, 1),
        float3(1, 0, 0),
        float3(1, 0, 0),
    };

    float3 up = Ups[threadID.z];

    //float3 up = abs(N.z) < 0.999 ? float3(0.0, 0.0, 1.0) : float3(1.0, 0.0, 0.0);

    const float3 tangent = normalize(cross(up, N));
    const float3 bitangent = normalize(cross(N, tangent));

    float3 color = float3(0,0,0);
    uint sampleCount = 0u;
    float deltaPhi = TWO_PI / 360.0;
    float deltaTheta = HALF_PI / 90.0;
    for (float phi = 0.0; phi < TWO_PI; phi += deltaPhi) {
        for (float theta = 0.0; theta < HALF_PI; theta += deltaTheta) {
            // Spherical to World Space in two steps...
            float3 tempVec = cos(phi) * tangent + sin(phi) * bitangent;
            float3 sampleVector = cos(theta) * N + sin(theta) * tempVec;
            color += envMap.Sample(LinearSampler, sampleVector, 0).rgb * cos(theta) * sin(theta);
            sampleCount++;
        }
    }

    irradianceMap[threadID] = float3(PI * color / float(sampleCount));
}
