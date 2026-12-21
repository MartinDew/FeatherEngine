module;

export module feather.volcano_renderer:scene_definitions;

import feather.core;
import feather.resources;
import Vex;
import :base_types;
import :buffer_view;
import :texture_view;
import feather.rendering;

export namespace feather {

struct ModelBank {
	using Handle = u32;
};

struct MaterialBank {
	using Handle = u32;
};

struct FontBank {
	using Handle = u32;
};

using Index = u32;

struct RenderVertex
{
	Vector3 position;
	Vector2 uvs;
	Vector3 normal;
	Vector3 tangent;
	Vector3 bitangent;
};

struct RenderLight
{
	enum class Type
	{
		DIRECTIONAL, POINT, SPOT
	};

	Type type;
	Color colorAndIntensity;
	Vector3 direction;
	Vector3 position;

	struct GPU
	{
		Color colorAndIntensity;
		Vector3 direction;
		u32 type;
		Vector3 position;
		float _pad;
	};

	bool operator==(const RenderLight&) const = default;
};

struct RenderRayTracingScene
{
	vex::AccelerationStructure sceneTLAS;

	struct GPU
	{
		vex::BindlessHandle vertexBufferHandle;
		vex::BindlessHandle indexBufferHandle;
		vex::BindlessHandle perGeometryDataHandle;
		vex::BindlessHandle sceneTLASHandle;
	};
};

struct RayTracingPerGeometryData
{
	u32 materialId;
	u32 primitiveIndexOffset;
};

struct RenderMesh
{
	u32 startElement = 0;
	u32 elementCount = 0;

	MaterialBank::Handle materialHandle;
	ModelBank::Handle modelHandle;
	u32 meshId;

	BufferView<Vertex> vertexBuffer;
	BufferView<Index> indexBuffer;

	struct GPU
	{
		u32 materialId;
		vex::BindlessHandle vertexBufferHandle;
	};
};

struct RenderMaterial
{
	Color diffuse = Color{1, 1, 1};
	Color emissive = Color{0, 0, 0};
	float roughness = 1;
	float metallic = 0;

	TextureView ARMTexture;
	TextureView diffuseTexture;
	TextureView emissiveTexture;
	TextureView normalsTexture;

	MaterialDomain domain = MaterialDomain::Opaque;

	vex::CullMode cullMode = vex::CullMode::Back;
	bool isWireframe = false;

	struct GPU
	{
		Color diffuse = Color{1, 1, 1};
		Color emissive = Color{0, 0, 0};
		float roughness = 1;
		float metallic = 0;

		vex::BindlessHandle ARMTextureHandle;
		vex::BindlessHandle diffuseTextureHandle;
		vex::BindlessHandle emissiveTextureHandle;
		vex::BindlessHandle normalsTextureHandle;
	};
};

struct RenderModel
{
	std::vector<u32> meshIds;
	vex::AccelerationStructure blas;
	u32 raytracingGeometryId;
};

struct RenderObject
{
	Matrix modelMatrix;
	Matrix invModelMatrix;
	ModelBank::Handle modelHandle;

	struct GPU
	{
		Matrix modelMatrix;
		Matrix invModelMatrix;
	};
};

struct RenderEnvironmentProbe
{
	TextureView irradiance_map;
	vex::i32 shIndex;

	TextureView prefiltererd_environment_map;

	struct GPU
	{
		vex::BindlessHandle irradiance_map;
		u32 shIndex;
		vex::BindlessHandle prefiltererd_environment_map;
		u32 prefiltered_env_map_mip_count;
	};
};

struct SHColor
{
	float RCoeffs[9];
	float GCoeffs[9];
	float BCoeffs[9];
};

struct RenderAtmosphere
{
	Vector3 sun_direction;
	Color sun_color_and_intensity;
	Vector3 atmosphere_center;
	float top_atmosphere_height;
	float ground_height;
	float mie_scatt_scale = 1;
	float mie_extinction_scale = 1;
	float rayleigh_scale = 1;
	float ozone_scale = 1;

	TextureView transmittance_lut;
	TextureView sky_view_lut;
	TextureView aerial_perspective_lut;

	struct GPU
	{
		Color sun_color_and_intensity;

		Vector3 sun_direction;
		float ground_height;

		Vector3 atmosphere_center;
		float top_atmosphere_height;

		float mie_scatt_scale;
		float mie_extinction_scale;
		float rayleigh_scale;
		float ozone_scale;

		vex::BindlessHandle transmittance_lut_handle;
		vex::BindlessHandle sky_view_lut_handle;
		vex::BindlessHandle aerial_perspective_lut_handle;
	};
};

struct RenderEnvironment
{
	RenderScene::EnvironmentSettings::EnvironmentType type;
	TextureView skybox_texture;

	RenderAtmosphere atmosphere;
	BufferView<RenderAtmosphere::GPU> atmosphere_params_buffer;

	// Probe 0 is always global env map
	std::vector<RenderEnvironmentProbe> environment_probes;
	std::vector<SHColor> env_shs;

	TextureView brdf_lut;
	BufferView<RenderEnvironmentProbe::GPU> env_probe_buffer;
	BufferView<SHColor> env_sh_buffer;

	struct GPU
	{
		vex::BindlessHandle skybox_handle;
		vex::BindlessHandle atmosphere_buffer_handle;

		vex::BindlessHandle brdf_lut_handle;
		vex::BindlessHandle env_probe_buffer_handle;
		u32 num_env_probes;

		vex::BindlessHandle env_sh_buffer_handle;
		bool use_atmosphere;
	};
};

struct RenderGPUScene
{
	struct GPU
	{
		// SRVs
		vex::BindlessHandle lightBufferHandle;
		u32 lightCount;
		vex::BindlessHandle materialsBufferHandle;
		vex::BindlessHandle meshBufferHandle;
		vex::BindlessHandle objectBufferHandle;

		// CBVs
		vex::BindlessHandle raytracingSceneHandle;
		vex::BindlessHandle environmentBufferHandle;
		vex::BindlessHandle viewBufferHandle;
	};
};

struct RenderFont
{
	struct Glyph
	{
		u32 w, h;
		int xOffset, yOffset;
		u32 adv;
		Vector2 uv0, uv1;
	};

	float sdfCutoff;
	u32 lineHeight;
	std::unordered_map<char, Glyph> glyphs;
	TextureView atlasTexture;
};

struct RenderView
{
	struct GPU
	{
		Matrix viewMatrix;
		Matrix invViewMatrix;
		Matrix projMatrix;
		Matrix invProjMatrix;
		Matrix viewProjMatrix;
		Matrix invViewProjMatrix;
		Vector3 cameraPosition;
		float _pad0;
		Vector2 viewSizePixels;
		Vector2 pixelSize;
		Vector2 nearPlaneWorldSize;
		float _pad1;
		float _pad2;
		Vector3 nearPlaneWorldCenter;
		float _pad3;
	};
};

}