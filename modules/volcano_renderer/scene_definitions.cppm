module;

export module feather.volcano_renderer:scene_definitions;

import feather.core;
import feather.resources;
import Vex;
import :base_types;
import :buffer_view;
import :texture_view;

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
	TextureView irradianceMap;
	vex::i32 shIndex;

	TextureView prefiltererdEnvironmentMap;

	struct GPU
	{
		vex::BindlessHandle irradianceMap;
		u32 shIndex;
		vex::BindlessHandle prefiltererdEnvironmentMap;
		u32 prefilteredEnvMapMipCount;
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
	RenderLight sunLight;
	TextureView transmittanceLUT;
	TextureView skyViewLUT;
	TextureView aerialPerspectiveLUT;
	Vector3 atmosphereCenter;
	float topAtmosphereHeight;
	float groundHeight;
	float MieScattScale = 1;
	float MieExtinctionScale = 1;
	float RayleighScale = 1;
	float OzoneScale = 1;

	struct GPU
	{
		Color sunColorAndIntensity;

		Vector3 sunDirection;
		float groundHeight;

		Vector3 atmosphereCenter;
		float topAtmosphereHeight;

		float MieScattScale;
		float MieExtinctionScale;
		float RayleighScale;
		float OzoneScale;

		vex::BindlessHandle transmittanceLUTHandle;
		vex::BindlessHandle skyViewLUTHandle;
		vex::BindlessHandle aerialPerspectiveLUTHandle;
	};
};

struct RenderEnvironment
{
	enum class EnvironmentType
	{
		None = 0,
		CubeMapSkybox = 1,
		EquirectangularSkybox = 2,
		Atmosphere = 3
	} type;
	TextureView skyboxTexture;

	RenderAtmosphere atmosphereParams;
	BufferView<RenderAtmosphere::GPU> atmosphereParamsBuffer;

	// Probe 0 is always global env map
	std::vector<RenderEnvironmentProbe> environmentProbes;
	std::vector<SHColor> envSHs;

	TextureView BRDFLUT;
	BufferView<RenderEnvironmentProbe::GPU> envProbeBuffer;
	BufferView<SHColor> envSHBuffer;

	struct GPU
	{
		vex::BindlessHandle skyboxHandle;
		vex::BindlessHandle atmosphereBufferHandle;

		vex::BindlessHandle BRDFLUT;
		vex::BindlessHandle envProbeBuffer;
		u32 numEnvProbes;

		vex::BindlessHandle envSHBuffer;
		bool useAtmsophere;
	};
};

struct scene_definitions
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