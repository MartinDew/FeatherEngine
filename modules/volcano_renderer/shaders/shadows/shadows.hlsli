#pragma once
#include <lights.hlsli>
#include <scene.hlsli>
#include <samplers.hlsli>

struct ShadowProjection
{
    float4x4 view_proj_matrix;
    float4x4 inv_view_proj_matrix;
};

struct PointShadowData
{
    uint shadow_map_handle;
    ShadowProjection faces[6];
};

struct CascadeData
{
    float4x4 view_proj_matrix;
    float start_distance;
    float end_distance;
};

struct DirectionalShadowData
{
    uint shadow_map_handle;
    CascadeData cascades[4];
    float3 view_pos;
    float3 view_direction; // amplitude is range
};

struct SpotShadowData
{
    uint shadow_map_handle;
    ShadowProjection projection;
};

float compute_projection_shadow(float3 world_pos, float3 normal_bias, float4x4 light_view_proj, uint shadow_map_handle, float shadow_bias = 0, uint shadow_map_index = 0)
{
	if (shadow_map_handle == GInvalidBindlessHandle)
	    return 0.0f;

    Texture2DArray<float> shadowMap = GetBindlessResource(shadow_map_handle);
    float4 coords = mul(light_view_proj, float4(world_pos + normal_bias, 1));
    float3 projCoords = coords.xyz / coords.w;
    float2 projUV = projCoords.xy * 0.5 + 0.5;
    if (!(projUV.x < 0.0 || projUV.x > 1.0 || projUV.y < 0.0 || projUV.y > 1.0))
    {
        projUV.y = 1.0 - projUV.y;

        float total = 0;

        const int PCFKernelSize = 4;
        const int PCFHalfKernelSize = (PCFKernelSize / 2);

        [unroll] for (int x = -PCFHalfKernelSize; x < -PCFHalfKernelSize + PCFKernelSize; x++)
        {
            [unroll] for (int y = -PCFHalfKernelSize; y < -PCFHalfKernelSize + PCFKernelSize; y++)
            {
                total += shadowMap.SampleCmpLevelZero(ShadowSampler, float3(projUV.xy, shadow_map_index), projCoords.z - shadow_bias, int2(x, y));
            }
        }

        return total / pow(PCFKernelSize, 2.0f);
    }

    return 0.0f;
}

float compute_directional_shadow(float3 world_pos, float3 normal, DirectionalShadowData shadow_info)
{
    float dist = distance(world_pos, shadow_info.view_pos);

    if (dist > length(shadow_info.view_direction))
        return 1;

    uint cascade_id = 0;
    [unroll] for (; cascade_id < 4; cascade_id++)
    {
        if (dist >= shadow_info.cascades[cascade_id].start_distance &&
            dist < shadow_info.cascades[cascade_id].end_distance)
        {
            break;
        }
    }

    return 1 - compute_projection_shadow(world_pos, normal * 0.1, shadow_info.cascades[cascade_id].view_proj_matrix, shadow_info.shadow_map_handle, 0.005, cascade_id);
}

float compute_spot_shadow(float3 world_pos, float3 normal, SpotShadowData shadow_info)
{
    return 1 - compute_projection_shadow(world_pos, normal * 0.01, shadow_info.projection.view_proj_matrix, shadow_info.shadow_map_handle, 0);
}

float compute_point_shadow(float3 world_pos, float3 normal, PointShadowData shadow_info)
{
    return 1;
}
