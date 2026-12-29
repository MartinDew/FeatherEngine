#include <Vex.hlsli>
#include <lights.hlsli>
#include <scene.hlsli>

struct UniformStruct
{
	uint scene_buffer_handle;
	uint object_id;
	uint mesh_id;
	float4x4 view_proj_matrix;
};

VEX_UNIFORMS(UniformStruct, uniforms);

float4 VSMain(uint vertex_id : SV_VertexID) : SV_POSITION
{
	ConstantBuffer<Scene> scene_buffer = GetBindlessResource(uniforms.scene_buffer_handle);
	ConstantBuffer<View> view_buffer = GetBindlessResource(scene_buffer.viewBufferHandle);
	StructuredBuffer<Mesh> mesh_buffer = GetBindlessResource(scene_buffer.meshBufferHandle);
	StructuredBuffer<Object> object_buffer = GetBindlessResource(scene_buffer.objectBufferHandle);
    StructuredBuffer<Vertex> vertex_buffer = GetBindlessResource(mesh_buffer[uniforms.mesh_id].vertexBufferHandle);

	Object object = object_buffer[uniforms.object_id];
	Vertex vertex = vertex_buffer[vertex_id];

    float3 world_pos = mul(object.modelMatrix, float4(vertex.position, 1)).xyz;
    return mul(uniforms.view_proj_matrix, float4(world_pos, 1));
}