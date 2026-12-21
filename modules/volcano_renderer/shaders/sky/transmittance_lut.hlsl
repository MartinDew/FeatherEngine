#include <Vex.hlsli>
#include <sky/atmosphere_helpers.hlsli>
#include <sky/atmosphere_constants.hlsli>

struct UniformStruct
{
    uint outputTexture;
    float2 atmosphereRange;
    int2 size;
};

VEX_UNIFORMS(UniformStruct, Uniforms);

static const RWTexture2D<float4> OutputLUT = GetBindlessResource(Uniforms.outputTexture);

float3 IntegrateTransmittance(AtmosphereParameters atmosphere, float3 P, float3 V)
{
    // Distance to top and bottom borders of the atmosphere. -1 == no hit
    float tBottom = RaySphereIntersectNearest(P, V, atmosphere.atmosphereCenter, atmosphere.groundHeight);
    float tTop = RaySphereIntersectNearest(P, V, atmosphere.atmosphereCenter, atmosphere.topAtmosphereHeight);

    float tMax = 0.0f;
    if (tBottom < 0.0f)
    {
        if (tTop < 0.0f)
        {
            tMax = 0.0f; // No intersection with earth nor atmosphere: stop right away
            return 0;
        }
        else
        {
            tMax = tTop;
        }
    }
    else
    {
        if (tTop > 0.0f)
        {
            tMax = min(tTop, tBottom);
        }
    }

    uint sampleCount = 256;

    float3 transmittance = 0;
    float sampleSegmentT = 0.3;
    float stepSize = tMax / sampleCount;
    float t = 0;

    for (float s = 0.0f; s < sampleCount; s += 1.0f)
    {
        float newT = tMax * (s + sampleSegmentT) / sampleCount;
        stepSize = newT - t;
        t = newT;

        float3 SampleP = P + t * V;

        MediumSampleRGB medium = SampleMediumRGB(atmosphere, SampleP);

        transmittance += medium.extinction * stepSize;
    }
    return transmittance;
}

[numthreads(NUM_THREAD_X, NUM_THREAD_Y, 1)]
void build_transmittance_lut(uint2 threadID : SV_DispatchThreadID)
{
    if (threadID.x >= Uniforms.size.x || threadID.y >= Uniforms.size.y)
        return;

    float2 uv = (float2(threadID) + 0.5) / float2(Uniforms.size);
    AtmosphereParameters atmosphere = (AtmosphereParameters)0;
    atmosphere.groundHeight = Uniforms.atmosphereRange.x;
    atmosphere.topAtmosphereHeight = Uniforms.atmosphereRange.y;
    atmosphere.MieScattScale = 1;
    atmosphere.MieExtinctionScale = 1;
    atmosphere.RayleighScale = 1;
    atmosphere.OzoneScale = 1;
    float2 r_mu = UvToLutTransmittanceParams(atmosphere, uv);

    float3 P = float3(0, 0, r_mu.x);
    float3 V = float3(0, sqrt(1 - r_mu.y * r_mu.y), r_mu.y);

    float3 transmittance = exp(-IntegrateTransmittance(atmosphere, P, V));

    OutputLUT[threadID] = float4(transmittance, 1);
}