#pragma once
#include <Vex.hlsli>
#include <pbr_brdf.hlsli>
#include <random.hlsli>
#include <samplers.hlsli>

#ifndef NUM_SAMPLES
#define NUM_SAMPLES 1024
#endif

float3 ImportanceSampleBRDF(float2 random, float roughness, float3 N)
{
    float a2 = pow(roughness, 4);
    float phi = 2 * PI * random.x;
    float cosTheta = sqrt((1.0f - random.y) / (random.y * (a2 - 1) + 1));
    float sinTheta = sqrt(1.0f - cosTheta * cosTheta);

    float3 H;
    H.x = sinTheta * cos(phi);
    H.y = sinTheta * sin(phi);
    H.z = cosTheta;

    // Tangent to world space
    float3 upVector = abs(N.z) < 0.999 ? float3(0.0, 0.0, 1.0) : float3(1.0, 0.0, 0.0);
    float3 tangentX = normalize(cross(upVector, N));
    float3 tangentY = cross(N, tangentX);
    return tangentX * H.x + tangentY * H.y + N * H.z;
}

float3 PrefilterEnvMap(TextureCube<float3> envMap, float roughness, float3 R, float imgSize)
{
    float3 N = R;
    float3 V = R;

    float3 prefilteredColor = float3(0, 0, 0);
    float totalWeight = 0.0;
    for (uint i = 0u; i < NUM_SAMPLES; i++) {
        float2 Xi = Hammersley(i, NUM_SAMPLES);
        float3 H = ImportanceSampleBRDF(Xi, roughness, N);
        float VoH = dot(V, H);

        // Since N = V in our approximation
        float NoH = VoH;

        // Use microfacet normal H to find L
        float3 L = 2.0 * VoH * H - V;

        float NoL = saturate(dot(N, L));
        // Clamp 0 <= NoH <= 1
        NoH = saturate(NoH);

        if (NoL > 0.0) {
            // Based off https://developer.nvidia.com/gpugems/GPUGems3/gpugems3_ch20.html
            // Typically you'd have the following:
            // float pdf = D_GGX(NoH, roughness) * NoH / (4.0 * VoH);
            // but since V = N => VoH == NoH
            float pdf = D_GGX(NoH, roughness) / 4.0 + 0.001;
            // Solid angle of current sample -- bigger for less likely samples
            float omegaS = 1.0 / (float(NUM_SAMPLES) * pdf + 0.0001);
            // Solid angle of texel
            float omegaP = 4.0 * PI / (6.0 * imgSize * imgSize);
            // Mip level is determined by the ratio of our sample's solid angle to a texel's solid angle
            float mipLevel = max(0.5 * log2(omegaS / omegaP), 0.0);
            prefilteredColor += envMap.Sample(LinearSampler, L, mipLevel).rgb * NoL;
            totalWeight += NoL;
        }
    }
    return prefilteredColor / totalWeight;
}

float2 IntegrateBRDF(float roughness, float NoV)
{
    float3 V;
    V.x = sqrt(1.0 - NoV * NoV);
    V.y = 0.0;
    V.z = NoV;

    const float3 N = float3(0.0, 0.0, 1.0);

    float fA = 0.0;
    float fB = 0.0;

    for (uint i = 0; i < NUM_SAMPLES; i++)
    {
        float2 random = Hammersley(i, NUM_SAMPLES);
        float3 H = ImportanceSampleBRDF(random, roughness, N);
        float3 L = 2.0 * dot(V, H) * H - V;

        float NoL = saturate(dot(N, L));
        float NoH = saturate(dot(N, H));
        float VoH = saturate(dot(V, H));

        if (NoL > 0)
        {
            float V_pdf = V_HeightCorrelatedSmith(NoV, NoL, roughness) * VoH * NoL / NoH;
            float Fc = pow(1 - VoH, 5);
            fA += (1 - Fc) * V_pdf;
            fB += Fc * V_pdf;
        }
    }

    return 4.0f * float2(fA, fB) / float(NUM_SAMPLES);
}
