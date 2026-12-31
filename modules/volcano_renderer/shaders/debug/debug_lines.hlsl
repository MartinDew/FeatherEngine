#include <Vex.hlsli>
#include <Scene.hlsli>
#include <Samplers.hlsli>

struct UniformStruct
{
    uint vertexBufferHandle;
    uint viewBufferHandle;
};

VEX_UNIFORMS(UniformStruct, Uniforms);

struct DebugVertex
{
    float3 position;
    float4 color;
};

struct Interpolants
{
    float4 position : SV_Position;
    float4 color : COLOR;
};

Interpolants VSMain(uint vertexId : SV_VertexID)
{
    StructuredBuffer<DebugVertex> vertexBuffer = GetBindlessResource(Uniforms.vertexBufferHandle);
    DebugVertex vertex = vertexBuffer[vertexId];

    ConstantBuffer<View> viewBuffer = GetBindlessResource(Uniforms.viewBufferHandle);

    Interpolants interp;
    interp.position = mul(mul(viewBuffer.projMatrix, viewBuffer.viewMatrix), float4(vertex.position, 1));
    interp.color = vertex.color;
    return interp;
}

float4 PSMain(Interpolants input) : SV_Target
{
    return input.color;
}
