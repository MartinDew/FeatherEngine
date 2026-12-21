#pragma once
#include <samplers.hlsli>

float3 CubemapCoordToDirection(uint3 cubemapTexCoord, uint imageSize)
{
    float2 uvc = (float2(cubemapTexCoord.xy) + 0.5) / imageSize;
    uvc = 2.0 * uvc - 1.0;
    uvc.y *= -1.0;
    switch (cubemapTexCoord.z) {
    case 0:
        return float3(1.0, uvc.y, -uvc.x);
    case 1:
        return float3(-1.0, uvc.y, uvc.x);
    case 2:
        return float3(uvc.x, 1.0, -uvc.y);
    case 3:
        return float3(uvc.x, -1.0, uvc.y);
    case 4:
        return float3(uvc.x, uvc.y, 1.0);
    default:
        return float3(-uvc.x, uvc.y, -1.0);
    }
}

float2 FullscreenUVFromVertexId(uint vertexId)
{
    return float2((vertexId << 1) & 2, vertexId & 2);
}

float GetViewDepth(float depth, float near, float far) {
    float ndc = depth * 2.0 - 1.0; // Map [0,1] to [-1,1]
    return (2.0 * near * far) / (far + near - ndc * (far - near));
}

float GetViewDepth(float depth, float4x4 M)
{
    float near = M[3][2] / (M[2][2] - 1.0f);
    float far  = M[3][2] / (M[2][2] + 1.0f);
    return GetViewDepth(depth, near, far);
}

float3 GetViewDirectionFromSVPosition(float2 svPos, float4x4 invView, float4x4 invProj)
{
    float3 viewSpaceDir = mul(invProj, float4(svPos, 0, 1)).xyz;
    return mul(invView, float4(viewSpaceDir, 0)).xyz;
}

float3 GetWorldSpaceFromDepth(float pixelDepth, float4x4 invViewProjMatrix, float2 uv)
{
    float3 clipSpace = float3(uv * 2 - 1, pixelDepth);

    float4 depthWorldPos = mul(invViewProjMatrix, float4(clipSpace, 1));
    depthWorldPos /= depthWorldPos.w;

    return depthWorldPos.xyz;
}

float3 GetWorldSpaceFromDepth(Texture2D<float> SceneDepth, float4x4 invViewProjMatrix, float2 uv)
{
    float pixelDepth = SceneDepth.SampleLevel(LinearSampler, float2(uv.x, 1 - uv.y), 0);
    return GetWorldSpaceFromDepth(pixelDepth, invViewProjMatrix, uv);
}

