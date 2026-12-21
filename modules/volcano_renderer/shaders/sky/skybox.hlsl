#include <Vex.hlsli>
#include <scene.hlsli>
#include <samplers.hlsli>
#include <sky/sky.hlsli>

static const float3 CubeVertices[8] =
{
    float3(-1, -1, -1),
    float3( 1, -1, -1),
    float3( 1,  1, -1),
    float3(-1,  1, -1),
    float3(-1, -1,  1),
    float3( 1, -1,  1),
    float3( 1,  1,  1),
    float3(-1,  1,  1),
};

static const uint CubeIndices[36] =
{
    // Front (-Z)
    0, 1, 2,
    0, 2, 3,

    // Back (+Z)
    4, 6, 5,
    4, 7, 6,

    // Left (-X)
    0, 3, 7,
    0, 7, 4,

    // Right (+X)
    1, 5, 6,
    1, 6, 2,

    // Bottom (-Y)
    0, 4, 5,
    0, 5, 1,

    // Top (+Y)
    3, 2, 6,
    3, 6, 7
};

struct UniformStruct
{
    uint viewDataBuffer;
    uint environmentBufferHandle;
};

VEX_UNIFORMS(UniformStruct, Uniforms);

static const ConstantBuffer<View> ViewDataBuffer = GetBindlessResource(Uniforms.viewDataBuffer);
static const ConstantBuffer<EnvironmentData> EnvironmentDataBuffer = GetBindlessResource(Uniforms.environmentBufferHandle);

struct PSInput
{
    float3 viewDirection : POSITION;
    float4 position : SV_Position;
};

PSInput VSMain(uint vertexId : SV_VertexID)
{
    uint index = CubeIndices[vertexId];
    float3 position = CubeVertices[index];

    PSInput psIn;
    psIn.position = mul(ViewDataBuffer.projMatrix, float4(position, 1));
    psIn.position.z = 0.9999;
    psIn.viewDirection = mul(ViewDataBuffer.invViewMatrix, float4(position, 0)).xyz;
    return psIn;
}

float4 PSMain(PSInput input) : SV_Target
{
    return float4(SampleSky(EnvironmentDataBuffer, float3(0,0,0), normalize(input.viewDirection)), 1);
}