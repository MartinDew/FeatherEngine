#pragma once
#include <Vex.hlsli>
#include <constants.hlsli>
#include <lights.hlsli>
#include <samplers.hlsli>

#include <sky/atmosphere_constants.hlsli>

float MiePhaseFunction_CornetteShanks(float g, float cosTheta)
{
	float k = 3.0 / (8.0 * PI) * (1.0 - g * g) / (2.0 + g * g);
	return k * (1.0 + cosTheta * cosTheta) / pow(1.0 + g * g - 2.0 * g * -cosTheta, 1.5);
}

float RayleighPhaseFunction(float cosTheta)
{
	float factor = 3.0f / (16.0f * PI);
	return factor * (1.0f + cosTheta * cosTheta);
}

// --------
// From S. Hillaire paper

float RaySphereIntersectNearest(float3 r0, float3 rd, float3 s0, float sR)
{
	float a = dot(rd, rd);
	float3 s0_r0 = r0 - s0;
	float b = 2.0 * dot(rd, s0_r0);
	float c = dot(s0_r0, s0_r0) - (sR * sR);
	float delta = b * b - 4.0*a*c;
	if (delta < 0.0 || a == 0.0)
	{
		return -1.0;
	}
	float sol0 = (-b - sqrt(delta)) / (2.0*a);
	float sol1 = (-b + sqrt(delta)) / (2.0*a);
	if (sol0 < 0.0 && sol1 < 0.0)
	{
		return -1.0;
	}
	if (sol0 < 0.0)
	{
		return max(0.0, sol1);
	}
	else if (sol1 < 0.0)
	{
		return max(0.0, sol0);
	}
	return max(0.0, min(sol0, sol1));
}

float GetTextureCoordFromUnitRange(float x, int texture_size) {
  return 0.5 / float(texture_size) + x * (1.0 - 1.0 / float(texture_size));
}

float GetUnitRangeFromTextureCoord(float u, int texture_size) {
  return (u - 0.5 / float(texture_size)) / (1.0 - 1.0 / float(texture_size));
}

float2 UvToLutTransmittanceParams(AtmosphereParameters Atmosphere, float2 uv)
{
	float x_mu = uv.x;
	float x_r = uv.y;

	float H = sqrt(Atmosphere.topAtmosphereHeight * Atmosphere.topAtmosphereHeight - Atmosphere.groundHeight * Atmosphere.groundHeight);
	float rho = H * x_r;
	float viewHeight = sqrt(rho * rho + Atmosphere.groundHeight * Atmosphere.groundHeight);

	float d_min = Atmosphere.topAtmosphereHeight - viewHeight;
	float d_max = rho + H;
	float d = d_min + x_mu * (d_max - d_min);
	float viewZenithCosAngle = d == 0.0 ? 1.0f : (H * H - rho * rho - d * d) / (2.0 * viewHeight * d);
	viewZenithCosAngle = clamp(viewZenithCosAngle, -1.0, 1.0);

	return float2(viewHeight, viewZenithCosAngle);
}

float2 LutTransmittanceParamsToUv(AtmosphereParameters Atmosphere, float altitude, float viewZenithCosAngle)
{
    float viewHeight = altitude + Atmosphere.groundHeight;

	float H = sqrt(max(0.0f, Atmosphere.topAtmosphereHeight * Atmosphere.topAtmosphereHeight - Atmosphere.groundHeight * Atmosphere.groundHeight));
	float rho = sqrt(max(0.0f, viewHeight * viewHeight - Atmosphere.groundHeight * Atmosphere.groundHeight));

	float discriminant = viewHeight * viewHeight * (viewZenithCosAngle * viewZenithCosAngle - 1.0) + Atmosphere.topAtmosphereHeight * Atmosphere.topAtmosphereHeight;
	float d = max(0.0, (-viewHeight * viewZenithCosAngle + sqrt(discriminant))); // Distance to atmosphere boundary

	float d_min = Atmosphere.topAtmosphereHeight - viewHeight;
	float d_max = rho + H;
	float x_mu = (d - d_min) / (d_max - d_min);
	float x_r = rho / H;

    return float2(x_mu, x_r);
}

float3 GetSunTransmittance(AtmosphereParameters atmosphere, float3 P)
{
    float3 toPlanetCenter = normalize(P - atmosphere.atmosphereCenter);
    float altitude = GetAltitudeInAtmosphere(atmosphere, P);
    float sunZenithCosAngle = dot(atmosphere.sunDirection, toPlanetCenter);
    float2 mu_r = LutTransmittanceParamsToUv(atmosphere, altitude, sunZenithCosAngle);

    Texture2D<float3> TransmittanceLUT = GetBindlessResource(atmosphere.transmittanceLUTHandle);

    return TransmittanceLUT.SampleLevel(LinearSampler, mu_r, 0);
}

struct RayMarchingResult
{
    float3 luminance;
    float3 transmittance;
};

RayMarchingResult RaymarchAtmosphereScattering(AtmosphereParameters atmosphere, float3 P, float3 V, float sceneDepth = -1)
{
    Texture2D<float3> TransmittanceLUT = GetBindlessResource(atmosphere.transmittanceLUTHandle);

    float3 sunDirection = atmosphere.sunDirection;
    float3 sunLight = atmosphere.sunColorAndIntensity.rgb * atmosphere.sunColorAndIntensity.w;

    float tBottom = RaySphereIntersectNearest(P, V, atmosphere.atmosphereCenter, atmosphere.groundHeight);
    float tTop = RaySphereIntersectNearest(P, V, atmosphere.atmosphereCenter, atmosphere.topAtmosphereHeight);

    RayMarchingResult res = (RayMarchingResult)0;
    res.transmittance = 1;

    float tMax = 0.0f;
    if (tBottom < 0.0f)
    {
        if (tTop < 0.0f)
        {
            // No intersection with earth nor atmosphere: stop right away
            return res;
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

    if (sceneDepth > 0 && sceneDepth < tMax)
    {
        tMax = sceneDepth;
    }

//    res.luminance = tMax / WorldToAtmosphereScale;
//    return res;

    float sampleCount = 50;
    float sampleSegmentT = 0.3;
    float stepSize = tMax / sampleCount;
    float t = 0;

    float cosTheta = dot(normalize(sunDirection), normalize(V));

    for (float s = 0.0f; s < sampleCount; s += 1.0f)
    {
        float newT = tMax * (s + sampleSegmentT) / sampleCount;
        stepSize = newT - t;
        t = newT;

        float3 SampleP = P + t * V;

        float3 toPlanetCenter = normalize(SampleP - atmosphere.atmosphereCenter);
        float altitude = GetAltitudeInAtmosphere(atmosphere, SampleP);

        float sunZenithCosAngle = dot(sunDirection, toPlanetCenter);
        float2 mu_r = LutTransmittanceParamsToUv(atmosphere, altitude, sunZenithCosAngle);

        float3 transmittanceToSun = TransmittanceLUT.SampleLevel(LinearSampler, mu_r, 0);

        // mnegate cosTheta because due to WorldDir being a "in" direction.
        float MiePhaseValue = MiePhaseFunction_CornetteShanks(MiePhaseG, -cosTheta);
        float RayleighPhaseValue = RayleighPhaseFunction(cosTheta);

        MediumSampleRGB medium = SampleMediumRGB(atmosphere, SampleP);

        float3 sampleTransmittance = exp(-medium.extinction * stepSize);

        float3 phaseTimesScattering = MiePhaseValue * medium.scatteringMie + RayleighPhaseValue * medium.scatteringRay;

        float tEarth = RaySphereIntersectNearest(SampleP, sunDirection, atmosphere.atmosphereCenter, atmosphere.groundHeight);
        float earthShadow = tEarth >= 0 ? 0 : 1;

        // TODO: Sample shadowmap
        float shadow = 1;

        // TODO: Implement multiscattering
        float3 multiscatteredLuminance = 0;

        float3 S = sunLight * (earthShadow * shadow * transmittanceToSun * phaseTimesScattering + multiscatteredLuminance);

        float3 SInt = (S - S * sampleTransmittance) / medium.extinction;

        res.luminance += res.transmittance * SInt;
        res.transmittance *= sampleTransmittance;
    }

	if (false && tMax == tBottom && tBottom > 0.0)
	{
		// Account for bounced light off the earth
		float3 SampleP = P + tBottom * V;
        float3 toPlanetCenter = normalize(SampleP - atmosphere.atmosphereCenter);
        float altitude = GetAltitudeInAtmosphere(atmosphere, SampleP);

        float sunZenithCosAngle = dot(sunDirection, toPlanetCenter);
        float2 mu_r = LutTransmittanceParamsToUv(atmosphere, altitude, sunZenithCosAngle);
		float3 transmittanceToSun = TransmittanceLUT.SampleLevel(LinearSampler, mu_r, 0).rgb;

		const float NdotL = saturate(dot(toPlanetCenter, sunDirection));
		res.luminance += sunLight * transmittanceToSun * res.transmittance * NdotL * GroundAlbedo / PI;
	}

    return res;
}