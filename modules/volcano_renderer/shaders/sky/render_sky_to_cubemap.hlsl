#include <Vex.hlsli>
#include <coordinates.hlsli>
#include <samplers.hlsli>
#include <sky/sky.hlsli>

struct UniformStruct
{
    uint envDataBufferHandle;
    uint destHandle;
    uint destSize;
};

VEX_UNIFORMS(UniformStruct, Uniforms);

[numthreads(NUM_THREAD_X, NUM_THREAD_X, 6)]
void RenderSkyToCubemap(uint3 threadID : SV_DispatchThreadID)
{
    ConstantBuffer<EnvironmentData> EnvDataBuffer = GetBindlessResource(Uniforms.envDataBufferHandle);
    RWTexture2DArray<float3> cubemapTexture = GetBindlessResource(Uniforms.destHandle);

    float3 dir = normalize(CubemapCoordToDirection(threadID, Uniforms.destSize));

    cubemapTexture[threadID] = SampleSky(EnvDataBuffer, float3(0,1,0), dir);
}