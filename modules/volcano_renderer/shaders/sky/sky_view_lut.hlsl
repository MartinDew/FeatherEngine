#include <Vex.hlsli>
#include <sky/atmosphere_helpers.hlsli>
#include <sky/atmosphere_constants.hlsli>
#include <sky/sky.hlsli>

struct UniformStruct
{
    uint outputTexture;
    uint sceneBufferHandle;
    uint2 size;
};

VEX_UNIFORMS(UniformStruct, Uniforms);

static const RWTexture2D<float4> OutputLUT = GetBindlessResource(Uniforms.outputTexture);

[numthreads(NUM_THREAD_X, NUM_THREAD_Y, 1)]
void BuildSkyViewLUT(uint2 threadID : SV_DispatchThreadID)
{
    if (threadID.x >= Uniforms.size.x || threadID.y >= Uniforms.size.y)
        return;

    ConstantBuffer<Scene> SceneBuffer = GetBindlessResource(Uniforms.sceneBufferHandle);
    ConstantBuffer<View> ViewBuffer = GetBindlessResource(SceneBuffer.viewBufferHandle);
    ConstantBuffer<EnvironmentData> EnvDataBuffer = GetBindlessResource(SceneBuffer.environmentBufferHandle);

    float2 uv = (float2(threadID) + 0.5) / float2(Uniforms.size);

    // TODO: Convert UV to sky view LUT params v = [-pi/2, pi/2], u = [0, 1]
    // Convert lut params to view direction
    // Evaluate sky in that direction

    float3 viewDirection = float3(0,0,0);

    EnvironmentData envData = EnvDataBuffer;
    //OutputLUT[threadID] = float4(SampleSky(envData, ViewBuffer.cameraPosition, viewDirection), 1);
}