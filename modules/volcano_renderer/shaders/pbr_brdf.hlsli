#pragma once
#include <constants.hlsli>

////////////////////////////////////////////////
// Normal Distribution Function (D)
////////////////////////////////////////////////

// GGX NDF
// From Walter et al. 2007, "Microfacet Models for Refraction through Rough Surfaces"
float D_GGX(float NoH, float roughness)
{
    float alpha = roughness * roughness;
    float a = NoH * alpha;
    float k = alpha / (1.0 - NoH * NoH + a * a);
    return k * k * PI_RCP;
}

////////////////////////////////////////////////
// Geometric Shadowing (G)
////////////////////////////////////////////////

// Height correlated Smith function
float V_HeightCorrelatedSmith(float NoV, float NoL, float roughness)
{
    float a2 = pow(roughness, 4);
    float GGXV = NoL * sqrt(NoV*NoV * (1 - a2) + a2);
    float GGXL = NoV * sqrt(NoL*NoL * (1 - a2) + a2);
    return 0.5f / (GGXV + GGXL);
}

////////////////////////////////////////////////
// Fresnel term (F)
////////////////////////////////////////////////

// Schlick approximation for Fresnel term (F)
float3 F_Schlick(float VoH, float3 f0)
{
    return f0 + (1.0 - f0) * pow(1.0 - max(VoH, 0), 5.0);
}

////////////////////////////////////////////////
// BRDFs
////////////////////////////////////////////////

float3 BRDF_Spec(float NoH, float NoV, float NoL, float VoH, float3 F_0, float roughness)
{
    return D_GGX(NoH, roughness) * F_Schlick(VoH, F_0) * V_HeightCorrelatedSmith(NoV, NoL, roughness);
}

float3 BRDF_Diffuse(float3 diffuseColor)
{
    return diffuseColor * PI_RCP;
}
