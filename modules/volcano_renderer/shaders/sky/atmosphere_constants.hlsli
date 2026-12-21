#pragma once
#include <lights.hlsli>

struct AtmosphereParameters
{
    float4 sunColorAndIntensity;
    float3 sunDirection;
    float groundHeight;

    float3 atmosphereCenter;
    float topAtmosphereHeight;

    float MieScattScale;
    float MieExtinctionScale;
    float RayleighScale;
    float OzoneScale;

    uint transmittanceLUTHandle;
    uint skyViewLUTHandle;
    uint aerialPerspectiveLUTHandle;
};

float max3(float3 v) {
    return max(max(v.x, v.y), v.z);
}

// All scattering units are in 1/km unit

static const float3 ScatteringWavelengths = float3(680, 550, 440);

// 1/km to 1/m
static const float DistanceScale = 0.001;
static const float MiePhaseG = 0.8;
static const float3 GroundAlbedo = float3(0.3, 0.3, 0.3);

static const float DensityScaleHeightRayleigh = 8; // km
static const float3 RayleighScatteringCoeff = float3(5.802, 13.558, 33.1) * DistanceScale; // 1/km

static const float DensityScaleHeightMie = 1.2; // km

static const float MieScatteringCoeff = 3.996f * DistanceScale; // 1/km
static const float MieExtinctionCoeff = 4.4f * DistanceScale; // 1/km
static const float MieAbsorptionCoeff = max(MieExtinctionCoeff - MieScatteringCoeff, 0); // 1/km

static const float3 OzoneAbsorptionCoeff = float3(0.650f, 1.881f, 0.085f) * DistanceScale; // 1/km

static const float SunDiskAngleCos = cos(0.5*0.505*3.14159 / 180.0);

static const float WorldToAtmosphereScale = rcp(1000.0f);

// Gets surface altitude in km
float GetAltitudeInAtmosphere(AtmosphereParameters atmosphere, float3 P)
{
    return distance(atmosphere.atmosphereCenter, P) - atmosphere.groundHeight;
}

struct MediumSampleRGB
{
	float3 scattering;
	float3 absorption;
	float3 extinction;

	float3 scatteringMie;
	float3 absorptionMie;
	float3 extinctionMie;

	float3 scatteringRay;
	float3 absorptionRay;
	float3 extinctionRay;

	float3 scatteringOzo;
	float3 absorptionOzo;
	float3 extinctionOzo;

	float3 albedo;
};

float getAlbedo(float scattering, float extinction)
{
	return scattering / max(0.001, extinction);
}

float3 getAlbedo(float3 scattering, float3 extinction)
{
	return scattering / max(0.001, extinction);
}

MediumSampleRGB SampleMediumRGB(AtmosphereParameters atmosphere, float3 P)
{
	const float surfaceAltitude = GetAltitudeInAtmosphere(atmosphere, P);

	const float densityMie = exp(-surfaceAltitude / DensityScaleHeightMie);
	const float densityRay = exp(-surfaceAltitude / DensityScaleHeightRayleigh);
	const float densityOzo = max(0.0, 1.0 - (abs(surfaceAltitude - 25.0) / 15.0));

	MediumSampleRGB s;

	s.scatteringMie = densityMie * (MieScatteringCoeff * atmosphere.MieScattScale);
	s.absorptionMie = densityMie * (MieAbsorptionCoeff * atmosphere.MieExtinctionScale);
	s.extinctionMie = densityMie * (MieExtinctionCoeff * atmosphere.MieExtinctionScale);

	s.scatteringRay = densityRay * (RayleighScatteringCoeff * atmosphere.RayleighScale);
	s.absorptionRay = 0.0f;
	s.extinctionRay = s.scatteringRay + s.absorptionRay;

	s.scatteringOzo = 0.0;
	s.absorptionOzo = densityOzo * (OzoneAbsorptionCoeff * atmosphere.OzoneScale);
	s.extinctionOzo = s.scatteringOzo + s.absorptionOzo;

	s.scattering = s.scatteringMie + s.scatteringRay + s.scatteringOzo;
	s.absorption = s.absorptionMie + s.absorptionRay + s.absorptionOzo;
	s.extinction = s.extinctionMie + s.extinctionRay + s.extinctionOzo;
	s.albedo = getAlbedo(s.scattering, s.extinction);

	return s;
}
