#pragma once
#include <Vex.hlsli>
#include <lights.hlsli>

// Persistent view agnostic data
struct Scene
{
    // SRVs
    uint lightBufferHandle;
    uint lightCount;
    uint materialsBufferHandle;
    uint meshBufferHandle;
    uint objectBufferHandle;

    // CBVs
    uint raytracingSceneHandle;
    uint environmentBufferHandle;
    uint viewBufferHandle;
};

// Per view data
struct View
{
    float4x4 viewMatrix;
    float4x4 invViewMatrix;
    float4x4 projMatrix;
    float4x4 invProjMatrix;
    float4x4 viewProjMatrix;
    float4x4 invViewProjMatrix;
    float3 cameraPosition;
    float _pad0;
    float2 viewSizePixels;
    float2 pixelSize;
    float2 nearPlaneWorldSize;
    float _pad1;
    float _pad2;
    float3 nearPlaneWorldCenter;
    float _pad3;
};

// Per mesh data
struct Mesh
{
    uint materialId;
    uint vertexBufferHandle;
};

// Per object data
struct Object
{
    float4x4 modelMatrix;
    float4x4 invModelMatrix;
};

struct EnvironmentData
{
    uint skyboxHandle;
    uint atmosphereBufferHandle;
    uint brdfLUTHandle;
    uint environmentProbleHandle;
    uint numEnvProbes;
    uint envSHBufferHandle;
};

struct EnvironmentProbe
{
    uint irradianceMapHandle;
    uint shIndex;
    uint prefilteredEnvHandle;
    uint prefilteredEnvMipCount;
};

struct Vertex
{
	float3 position;
	float2 uv;
	float3 normal;
	float3 tangent;
	float3 bitangent;
};
