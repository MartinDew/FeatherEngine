#pragma once

struct Material
{
    float4 diffuse;
    float4 emissive;
    float roughness;
    float metallic;

    uint ARMTextureHandle;
    uint diffuseTextureHandle;
    uint emissiveTextureHandle;
    uint normalsTextureHandle;
};

#define MATERIAL_DOMAIN_OPAQUE 0
#define MATERIAL_DOMAIN_TRANSLUSCENT 1
#define MATERIAL_DOMAIN_ALPHA_MASKED 2
