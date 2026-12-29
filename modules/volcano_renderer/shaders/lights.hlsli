#pragma once

struct Light
{
    float4 colorAndIntensity;
    float3 direction;
    uint type;
    float3 position;
    uint shadow_map_handle;
};

#define DIRECTIONAL_LIGHT_TYPE 0
#define POINT_LIGHT_TYPE 1
#define SPOT_LIGHT_TYPE 2
