#pragma once

struct Light
{
    float4 colorAndIntensity;
    float3 direction;
    uint type;
    float3 position;
    float range;
    float angle;
    uint shadow_info_id;
};

#define DIRECTIONAL_LIGHT_TYPE 0
#define POINT_LIGHT_TYPE 1
#define SPOT_LIGHT_TYPE 2
