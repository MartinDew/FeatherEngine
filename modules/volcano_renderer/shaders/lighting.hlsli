#pragma once
#include <Vex.hlsli>
#include <pbr_brdf.hlsli>
#include <mesh_rendering/material.hlsli>
#include <samplers.hlsli>
#include <scene.hlsli>
#include <SH.hlsli>
#include <sky/atmosphere_helpers.hlsli>
#include <shadows/shadows.hlsli>

struct LightingInput
{
    float3 V;
    float3 N;
    float3 L;
    float3 lightColor;
    float3 diffuseColor;
    float roughness;
    float metallic;
};

struct PixelMaterialData
{
    float4 diffuse;
    float3 emissive;
    float3 normal;
    float metallic;
    float roughness;
    float ambientOcclusion;
    float3 F0;
};

struct LightingResult
{
    float3 diffuse;
    float3 specular;
};


LightingResult EvaluateEnvironment(PixelMaterialData input, EnvironmentData envData, EnvironmentProbe envProbe, float3 viewDirection)
{
    LightingResult result = (LightingResult)0;

    if (envData.brdfLUTHandle == GInvalidBindlessHandle
        || envProbe.prefilteredEnvHandle == GInvalidBindlessHandle
        || envProbe.irradianceMapHandle == GInvalidBindlessHandle)
    {
        return result;
    }

    float3 L = reflect(-viewDirection, input.normal);

    float NoV = clamp(dot(input.normal, viewDirection), 1e-5, 1);

    Texture2D<float2> brdfLUT = GetBindlessResource(envData.brdfLUTHandle);
    TextureCube<float3> prefilteredEnv = GetBindlessResource(envProbe.prefilteredEnvHandle);
    TextureCube<float3> irradianceMap = GetBindlessResource(envProbe.irradianceMapHandle);

    float2 fab = brdfLUT.Sample(PointSampler, float2(NoV, input.roughness));

    float mipLevel = input.roughness * envProbe.prefilteredEnvMipCount;

    float3 radiance = prefilteredEnv.SampleLevel(LinearSampler, L, mipLevel);

    //float3 irradiance = irradianceMap.SampleLevel(LinearSampler, input.normal, 0);
	StructuredBuffer<SH::L2_RGB> shBuffer = GetBindlessResource(envData.envSHBufferHandle);
	SH::L2_RGB radianceSH = shBuffer[envProbe.shIndex];

	float3 irradiance = SH::CalculateIrradiance(radianceSH, input.normal);

    // Multiple scattering
    float3 Favg = input.F0 + (1 - input.F0) / 21.0f;

    float Ess = (fab.x + fab.y);
    float Ems = (1.0 - Ess);

    float3 FssEss = (input.F0 * fab.x + fab.y);
    float3 FmsEms = Ems * Ess * Favg / (1.0 - Favg * Ems);

    float3 kD = input.diffuse.rgb * (1 - FssEss + FmsEms);

    result.diffuse = (FmsEms + kD) * irradiance;
    result.specular = FssEss * radiance;

    return result;
}

float3 get_attenuated_light_color(Light light, float3 P)
{
    float d = distance(light.position, P);
    float r = light.range;

    float s = d / r;
    float window = clamp(1.0 - s*s*s*s, 0.0, 1.0);
    float att = (window * window) / (d * d + 1.0);
    return light.colorAndIntensity.rgb * light.colorAndIntensity.w * att;
}

LightingResult evaluate_brdf(PixelMaterialData input, float3 L, float3 V)
{
    float3 H = normalize(L + V);
    float NoV = clamp(dot(input.normal, V), 1e-5, 1);
    float NoH = max(dot(input.normal, H), 0);
    float NoL = max(dot(input.normal, L), 0);
    float VoH = max(dot(V, H), 0);

    LightingResult result;
    result.diffuse = max(BRDF_Diffuse(input.diffuse.rgb) * NoL, 0);
    result.specular = max(BRDF_Spec(NoH, NoV, NoL, VoH, input.F0, input.roughness) * NoL, 0);
    return result;
}

LightingResult evaluate_directional_light(PixelMaterialData input, Light light, float3 V)
{
    float3 lightColor = light.colorAndIntensity.rgb * light.colorAndIntensity.w;

    LightingResult result = evaluate_brdf(input, light.direction, V);
    result.diffuse *= lightColor;
    result.specular *= lightColor;
    return result;
}

LightingResult evaluate_point_light(PixelMaterialData input, Light light, float3 P, float3 V)
{
    LightingResult result = (LightingResult)0;

    float3 light_color = get_attenuated_light_color(light, P);
    if (!any(light_color))
        return result;

    result = evaluate_brdf(input, light.direction, V);
    result.diffuse *= light_color;
    result.specular *= light_color;
    return result;
}

LightingResult evaluate_spot_light(PixelMaterialData input, Light light, float3 P, float3 V)
{
    LightingResult result = (LightingResult)0;

    float3 L = normalize(light.position - P);
    float theta = dot(L, light.direction);
    if (theta < cos(radians(light.angle))) // hard cuttoff
        return result;

    float3 light_color = get_attenuated_light_color(light, P);
    if (!any(light_color))
        return result;

    result = evaluate_brdf(input, light.direction, V);
    result.diffuse *= light_color;
    result.specular *= light_color;
    return result;
}

LightingResult EvaluateSunLight(EnvironmentData envData, PixelMaterialData matData, float3 P, float3 V)
{
    ConstantBuffer<AtmosphereParameters> atmosphereBuffer = GetBindlessResource(envData.atmosphereBufferHandle);

    Light light;
    light.colorAndIntensity = atmosphereBuffer.sunColorAndIntensity;
    light.direction = atmosphereBuffer.sunDirection;

    if (RaySphereIntersectNearest(P, light.direction, atmosphereBuffer.atmosphereCenter, atmosphereBuffer.groundHeight) > 0)
    {
        float3 transmittance = GetSunTransmittance(atmosphereBuffer, P);
        light.colorAndIntensity.rgb *= transmittance;
    }

    return evaluate_directional_light(matData, light, V);
}

PixelMaterialData GetPixelMaterialData(
    Material mat,
    float2 UV,
    float3x3 TBN
)
{
    PixelMaterialData pixelMaterial;

    pixelMaterial.diffuse = mat.diffuse;
    if (mat.diffuseTextureHandle != GInvalidBindlessHandle)
    {
        Texture2D DiffuseTexture = GetBindlessResource(mat.diffuseTextureHandle);
        pixelMaterial.diffuse *= SAMPLE(DiffuseTexture, LinearSampler, UV);
    }

	pixelMaterial.normal = TBN[2];
    if (mat.normalsTextureHandle != GInvalidBindlessHandle && length(TBN[0]) > 0 && length(TBN[1]) > 0)
    {
        Texture2D NormalMap = GetBindlessResource(mat.normalsTextureHandle);
        float3 normalMap = SAMPLE(NormalMap, LinearSampler, UV).rgb * 2 - 1;
		pixelMaterial.normal = normalize(mul(normalMap, TBN));
    }

	pixelMaterial.metallic = mat.metallic;
	pixelMaterial.roughness = mat.roughness;
	pixelMaterial.ambientOcclusion = 1;
    if (mat.ARMTextureHandle != GInvalidBindlessHandle)
    {
        Texture2D ARMTexture = GetBindlessResource(mat.ARMTextureHandle);
        float3 arm = SAMPLE(ARMTexture, LinearSampler, UV).rgb;

		pixelMaterial.ambientOcclusion = arm.r;
        pixelMaterial.roughness *= arm.g;
		pixelMaterial.metallic *= arm.b;
    }

	pixelMaterial.emissive = mat.emissive.rgb;
    if (mat.emissiveTextureHandle != GInvalidBindlessHandle)
    {
        Texture2D emissiveTexture = GetBindlessResource(mat.emissiveTextureHandle);
        pixelMaterial.emissive *= SAMPLE(emissiveTexture, LinearSampler, UV).rgb;
    }

    static const float DIELECTRIC_SPECULAR = 0.04;
    static const float MIN_ROUGHNESS = 0.045;
    pixelMaterial.F0 = lerp((float3)DIELECTRIC_SPECULAR, pixelMaterial.diffuse.rgb, pixelMaterial.metallic);
    pixelMaterial.diffuse.rgb = pixelMaterial.diffuse.rgb * (1 - DIELECTRIC_SPECULAR) * (1.f - pixelMaterial.metallic);
    pixelMaterial.roughness = max(pixelMaterial.roughness, MIN_ROUGHNESS);

    return pixelMaterial;
}

struct FullLightingParams
{
#if HWRT_ENABLE && RAY_TRACED_SHADOWS
    RayTracingScene rtScene;
#endif
    EnvironmentData envData;
    PixelMaterialData matData;
    Scene scene;

    float3 P;
    float3 V;
};

float3 EvaluateFullLighting(FullLightingParams params)
{
    LightingResult totalLighting = (LightingResult)0;

    if (params.envData.environmentProbleHandle != GInvalidBindlessHandle)
    {
        StructuredBuffer<EnvironmentProbe> ProbesBuffer = GetBindlessResource(params.envData.environmentProbleHandle);
        for (uint i = 0; i < params.envData.numEnvProbes; i++)
        {
            EnvironmentProbe probe = ProbesBuffer[i];
            LightingResult lighting = EvaluateEnvironment(params.matData, params.envData, probe, params.V);
            totalLighting.diffuse += lighting.diffuse;
            totalLighting.specular += lighting.specular;
        }
    }

//     if (params.envData.atmosphereBufferHandle != GInvalidBindlessHandle)
//     {
//         LightingResult lighting = EvaluateSunLight(params.envData, params.matData, params.P, params.V);
//         totalLighting.diffuse += lighting.diffuse;
//         totalLighting.specular += lighting.specular;
//     }

	StructuredBuffer<Light> lightsBuffer = GetBindlessResource(params.scene.lightBufferHandle);
	for (uint i = 0; i < params.scene.lightCount; i++)
    {
		Light light = lightsBuffer[i];
		if (light.colorAndIntensity.w < 0)
		    continue;

		if (light.type == DIRECTIONAL_LIGHT_TYPE)
		{
            StructuredBuffer<DirectionalShadowData> shadow_maps = GetBindlessResource(params.scene.directional_shadow_buffer_handle);
		    const float shadow = compute_directional_shadow(params.P, params.matData.normal, shadow_maps[light.shadow_info_id]);
		    if (shadow > 0)
		    {
                LightingResult lighting = evaluate_directional_light(params.matData, light, params.V);
                totalLighting.diffuse += lighting.diffuse * shadow;
                totalLighting.specular += lighting.specular * shadow;
		    }
		}
		else if (light.type == POINT_LIGHT_TYPE)
		{
		    StructuredBuffer<PointShadowData> shadow_maps = GetBindlessResource(params.scene.point_shadow_buffer_handle);
		    const float shadow = compute_point_shadow(params.P, params.matData.normal, shadow_maps[light.shadow_info_id]);
		    if (shadow > 0)
		    {
		        LightingResult lighting = evaluate_point_light(params.matData, light, params.P, params.V);
                totalLighting.diffuse += lighting.diffuse * shadow;
                totalLighting.specular += lighting.specular * shadow;
		    }
		}
		else if (light.type == SPOT_LIGHT_TYPE)
        {
            StructuredBuffer<SpotShadowData> shadow_maps = GetBindlessResource(params.scene.spot_shadow_buffer_handle);
            const float shadow = compute_spot_shadow(params.P, params.matData.normal, shadow_maps[light.shadow_info_id]);
            if (shadow > 0)
            {
                LightingResult lighting = evaluate_spot_light(params.matData, light, params.P, params.V);
                totalLighting.diffuse += lighting.diffuse * shadow;
                totalLighting.specular += lighting.specular * shadow;
            }
        }
    }

    return (totalLighting.diffuse + totalLighting.specular) * params.matData.ambientOcclusion + params.matData.emissive;
}

LightingResult AccumulateLighting(LightingResult a, LightingResult b)
{
    LightingResult res;
    res.diffuse = a.diffuse + b.diffuse;
    res.specular = a.specular + b.specular;
    return res;
}