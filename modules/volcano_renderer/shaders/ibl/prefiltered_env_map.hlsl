#include <Vex.hlsli>
#include <ibl/image_based_lighting.hlsli>
#include <coordinates.hlsli>

struct UniformStruct
{
    uint sourceHandle;
    uint destHandle;
    uint size;
	uint sourceSize;
    float roughness;
};

VEX_UNIFORMS(UniformStruct, Uniforms);

[numthreads(NUM_THREAD_X, NUM_THREAD_X, 6)]
void GeneratePrefilteredEnvironmentMap(uint3 threadID : SV_DispatchThreadID)
{
    uint mipSize = Uniforms.size;

    if (threadID.x >= mipSize || threadID.y >= mipSize)
    {
        return;
    }

    float3 R = normalize(CubemapCoordToDirection(threadID, mipSize));

    TextureCube<float3> envMapTexture = GetBindlessResource(Uniforms.sourceHandle);
    RWTexture2DArray<float3> prefilteredTexture = GetBindlessResource(Uniforms.destHandle);

    if (Uniforms.roughness == 0)
    {
        prefilteredTexture[threadID] = envMapTexture.SampleLevel(LinearSampler, R, 0);
        return;
    }

    float3 color = PrefilterEnvMap(envMapTexture, Uniforms.roughness, R, Uniforms.sourceSize);
    prefilteredTexture[threadID] = color;
}