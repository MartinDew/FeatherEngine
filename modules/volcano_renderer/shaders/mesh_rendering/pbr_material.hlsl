#include <Vex.hlsli>
#include <mesh_rendering/material.hlsli>
#include <lighting.hlsli>
#include <scene.hlsli>
#include <sky/sky.hlsli>

struct UniformStruct
{
	uint sceneDataBuffer;
	uint meshId;
	uint objectId;
};

VEX_UNIFORMS(UniformStruct, Uniforms);

struct VSOutput
{
    float4 position : SV_POSITION;
    float3 worldPos : POSITION;
    float2 uv : TEXCOORD0;
	float3 normal : NORMAL0;
	float3 tangent : NORMAL1;
	float3 bitangent : NORMAL2;
};

VSOutput VSMain(uint vertexId : SV_VertexID)
{
	ConstantBuffer<Scene> sceneBuffer = GetBindlessResource(Uniforms.sceneDataBuffer);

	StructuredBuffer<Mesh> meshesBuffer = GetBindlessResource(sceneBuffer.meshBufferHandle);
	Mesh mesh = meshesBuffer[Uniforms.meshId];

    StructuredBuffer<Vertex> vertexBuffer = GetBindlessResource(mesh.vertexBufferHandle);
	Vertex vertex = vertexBuffer[vertexId];

	ConstantBuffer<View> viewDataBuffer = GetBindlessResource(sceneBuffer.viewBufferHandle);
	StructuredBuffer<Object> objectDataBuffer = GetBindlessResource(sceneBuffer.objectBufferHandle);
	Object object = objectDataBuffer[Uniforms.objectId];

    VSOutput vs;
    vs.uv = vertex.uv;
    vs.worldPos = mul(object.modelMatrix, float4(vertex.position, 1)).xyz;
    vs.position = mul(mul(viewDataBuffer.projMatrix, viewDataBuffer.viewMatrix), float4(vs.worldPos, 1));

	vs.normal = mul(transpose(object.invModelMatrix), float4(vertex.normal, 0)).xyz;
	vs.tangent = mul(transpose(object.invModelMatrix), float4(vertex.tangent, 0)).xyz;
	vs.bitangent = mul(transpose(object.invModelMatrix), float4(vertex.bitangent, 0)).xyz;
    return vs;
}

float4 PSMain(VSOutput input) : SV_Target
{
	ConstantBuffer<Scene> sceneBuffer = GetBindlessResource(Uniforms.sceneDataBuffer);

	StructuredBuffer<Mesh> meshesBuffer = GetBindlessResource(sceneBuffer.meshBufferHandle);
	StructuredBuffer<Material> materialsBuffer = GetBindlessResource(sceneBuffer.materialsBufferHandle);

	ConstantBuffer<View> viewDataBuffer = GetBindlessResource(sceneBuffer.viewBufferHandle);
	ConstantBuffer<EnvironmentData> envDataBuffer = GetBindlessResource(sceneBuffer.environmentBufferHandle);

    Material mat = materialsBuffer[meshesBuffer[Uniforms.meshId].materialId];

	float3 totalLight = 0;

	float3 V = normalize(viewDataBuffer.cameraPosition - input.worldPos.xyz);
	float3 T = normalize(input.tangent);
	float3 B = normalize(input.bitangent);
	float3 N = normalize(input.normal);

	PixelMaterialData matData = GetPixelMaterialData(mat, input.uv, float3x3(T, B, N));

#if MATERIAL_DOMAIN == MATERIAL_DOMAIN_TRANSLUSCENT
	//if (dot(L, N) < 0)
	//	N = -N;
#endif

#if MATERIAL_DOMAIN == MATERIAL_DOMAIN_ALPHA_MASKED
	if (matData.diffuse.a < 0.5)
	{
		discard;
	}
#endif

	FullLightingParams params;
#if HWRT_ENABLE
	ConstantBuffer<RayTracingScene> raytracingSceneDataBuffer = GetBindlessResource(sceneBuffer.raytracingSceneHandle);
	params.rtScene = raytracingSceneDataBuffer;
#endif
	params.envData = envDataBuffer;
	params.matData = matData;
	params.scene = sceneBuffer;
	params.P = input.worldPos.xyz;
	params.V = V;

	totalLight += EvaluateFullLighting(params);

#if HWRT_ENABLE
	float3 R = normalize(reflect(V, N));
	RayQueryResult hitResult;
	if (QueryScene(raytracingSceneDataBuffer, input.worldPos.xyz, -R, hitResult))
	{
		Material bounceMat = materialsBuffer[hitResult.materialId];
		RayTracingVertex vert = hitResult.vertex;
		PixelMaterialData bounceMatData = GetPixelMaterialData(bounceMat, vert.uv, float3x3(vert.tangent, vert.bitangent, vert.normal));

		params.matData = bounceMatData;
		params.P = vert.position;
		params.V = R;
		totalLight += EvaluateFullLighting(params);
	}
	else
	{
		totalLight += SampleSky(envDataBuffer.skyboxHandle, params.P, -R);
	}
#endif

    //return float4(matData.ambientOcclusion, matData.roughness, matData.metallic, 1);
    //return float4(matData.roughness.xxx, 1);
    //return float4(matData.diffuse.rgb, 1);
	//return float4(normalize(abs(input.tangent)), 1);

    return float4(totalLight, mat.diffuse.a);
}
