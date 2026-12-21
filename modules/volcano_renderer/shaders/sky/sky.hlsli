#pragma once
#include <scene.hlsli>

#define ENV_TYPE_CUBEMAP_SKYBOX 1
#define ENV_TYPE_EQUIRECTANGULAR_SKYBOX 2
#define ENV_TYPE_ATMOSPHERE 3

#if ENVIRONMENT_TYPE == ENV_TYPE_ATMOSPHERE
#include <sky/atmosphere_helpers.hlsli>
#endif

float3 SampleSky(EnvironmentData envData, float3 P, float3 V)
{
#if ENVIRONMENT_TYPE == ENV_TYPE_CUBEMAP_SKYBOX
    TextureCube<float4> Skybox = GetBindlessResource(envData.skyboxHandle);
    V.x = -V.x;
    return Skybox.Sample(LinearSampler, V).rgb;
#elif ENVIRONMENT_TYPE == ENV_TYPE_EQUIRECTANGULAR_SKYBOX
    Texture2D<float4> Skybox = GetBindlessResource(envData.skyboxHandle);
    static const float2 invAtan = float2(0.1591, 0.3183);
    float2 uv = float2(atan2(V.z, V.x), asin(-V.y));
    uv *= invAtan;
    uv += 0.5;
    return Skybox.Sample(LinearSampler, uv).rgb;
#elif ENVIRONMENT_TYPE == ENV_TYPE_ATMOSPHERE
    ConstantBuffer<AtmosphereParameters> atmosphereBuffer = GetBindlessResource(envData.atmosphereBufferHandle);
    AtmosphereParameters atmosphere = atmosphereBuffer;
    return RaymarchAtmosphereScattering(atmosphere, P * WorldToAtmosphereScale, V).luminance;
#endif
    return float3(0,0,0);
}