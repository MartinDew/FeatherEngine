#include <Vex.hlsli>
#include <scene.hlsli>
#include <samplers.hlsli>
#include <sky/atmosphere_helpers.hlsli>
#include <sky/atmosphere_constants.hlsli>
#include <coordinates.hlsli>

struct UniformStruct
{
    uint sceneBufferHandle;
    uint transmittanceLUTHandle;
    uint atmosphereBufferHandle;
    uint sceneDepthHandle;
};

VEX_UNIFORMS(UniformStruct, Uniforms);

struct PSInput
{
    float3 viewDirection : POSITION;
    float4 position : SV_Position;
    float2 screenUV : TEXCOORD;
};

PSInput VSMain(uint vertexId : SV_VertexID)
{
    ConstantBuffer<Scene> SceneBuffer = GetBindlessResource(Uniforms.sceneBufferHandle);
    ConstantBuffer<View> ViewDataBuffer = GetBindlessResource(SceneBuffer.viewBufferHandle);

    float2 uv = FullscreenUVFromVertexId(vertexId);

    PSInput psIn;
    psIn.screenUV = uv;
    psIn.position = float4(uv * 2 - 1, 0.0f, 1.0f);
    psIn.viewDirection = GetViewDirectionFromSVPosition(psIn.position.xy, ViewDataBuffer.invViewMatrix, ViewDataBuffer.invProjMatrix);
    return psIn;
}

float3 DrawSunDisk(AtmosphereParameters atmosphere, float3 P, float3 V)
{
    float bloom = 0.0001;

    float innerDisk = SunDiskAngleCos;
    float outerDisk = SunDiskAngleCos - bloom;
    float VoL = dot(V, atmosphere.sunDirection);

    if (VoL > outerDisk)
    {
        float factor = pow(smoothstep(outerDisk, innerDisk, VoL), 100);

        if (RaySphereIntersectNearest(P, V, atmosphere.atmosphereCenter, atmosphere.groundHeight) < 0)
        {
            float3 transmittanceToSun = GetSunTransmittance(atmosphere, P);
            return atmosphere.sunColorAndIntensity.rgb * atmosphere.sunColorAndIntensity.w * transmittanceToSun * factor;
        }
    }
    return 0;
}

bool MoveToTopAtmosphere(AtmosphereParameters atmosphere, inout float3 P, float3 V)
{
	float viewHeight = distance(atmosphere.atmosphereCenter, P);
	if (viewHeight > atmosphere.topAtmosphereHeight)
	{
		float tTop = RaySphereIntersectNearest(P, V, atmosphere.atmosphereCenter, atmosphere.topAtmosphereHeight);
		if (tTop >= 0.0f)
		{
		    P = P + V * (tTop + 0.1);
		}
		else
		{
			// Ray is not intersecting the atmosphere
			return false;
		}
	}
	return true; // ok to start tracing
}

float4 PSMain(PSInput input) : SV_Target
{
    ConstantBuffer<AtmosphereParameters> AtmosphereParamsBuffer = GetBindlessResource(Uniforms.atmosphereBufferHandle);
    ConstantBuffer<Scene> SceneBuffer = GetBindlessResource(Uniforms.sceneBufferHandle);
    ConstantBuffer<View> ViewDataBuffer = GetBindlessResource(SceneBuffer.viewBufferHandle);

    float linearDepth = -1;
    if (Uniforms.sceneDepthHandle != GInvalidBindlessHandle)
    {
        Texture2D<float> SceneDepth = GetBindlessResource(Uniforms.sceneDepthHandle);
        float pixelDepth = SceneDepth.SampleLevel(LinearSampler, float2(input.screenUV.x, 1 - input.screenUV.y), 0);
        float3 depthWorldPos = GetWorldSpaceFromDepth(pixelDepth, ViewDataBuffer.invViewProjMatrix, input.screenUV);

        if (pixelDepth != 1)
        {
            linearDepth = distance(ViewDataBuffer.cameraPosition, depthWorldPos.xyz) * WorldToAtmosphereScale;
        }
    }

    AtmosphereParameters atmosphere = AtmosphereParamsBuffer;

    float3 P = ViewDataBuffer.cameraPosition * WorldToAtmosphereScale;
    float altitude = GetAltitudeInAtmosphere(atmosphere, P);
    float3 V = normalize(input.viewDirection);

    float4 totalLight = 0;
    if (linearDepth < 0)
    {
        totalLight += float4(DrawSunDisk(atmosphere, P, V), 1);
    }

    if (!MoveToTopAtmosphere(atmosphere, P, V))
    {
        return totalLight;
    }

    RayMarchingResult res = RaymarchAtmosphereScattering(atmosphere, P, V, linearDepth);

    //return float4(res.luminance.xxx / 10, 1);

    const float transmittance = dot(res.transmittance, float3(1.0f / 3.0f, 1.0f / 3.0f, 1.0f / 3.0f));
    return totalLight + float4(res.luminance, transmittance);
}