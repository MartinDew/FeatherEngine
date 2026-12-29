// Forward shader of the WebGPU renderer: PBR factors, a base color texture and unshadowed lights.
// Compiled to WGSL at startup. It has to run on OpenGL 3.3 and ES 3.0 too, so it uses no storage buffers.

// These match the uniform structs in webgpu_renderer.cpp.
static const uint MAX_LIGHTS = 16;

static const float LIGHT_TYPE_DIRECTIONAL = 0.0;
static const float LIGHT_TYPE_SPOT = 2.0;

struct Light {
    float3 position;
    float type;
    float3 direction;
    float spotAngleCos;
    float3 color;
    float range;
};

struct FrameData {
    float4x4 viewProj;
    float3 cameraPos;
    uint lightCount;
    Light lights[MAX_LIGHTS];
};

struct ObjectData {
    float4x4 model;
    float4x4 normalMatrix;
    float4 baseColorFactor;
    float3 emissiveFactor;
    float metallicFactor;
    float roughnessFactor;
};

struct DrawData {
    FrameData frame;
    ObjectData object;
};

// One uniform block and one texture only: on OpenGL 3.3 drivers with GL_ARB_compute_shader, wgpu leaves every
// block and texture at slot 0.
[[vk::binding(0)]] ConstantBuffer<DrawData> draw;
// In WGSL the sampler is a separate binding, right after the texture.
[[vk::binding(0, 1)]] Sampler2D baseColorTexture;

struct VSInput {
    [[vk::location(0)]] float3 position : POSITION;
    [[vk::location(1)]] float3 normal : NORMAL;
    [[vk::location(2)]] float2 uv : TEXCOORD;
};

struct Varyings {
    [[vk::location(0)]] float3 worldPos : WORLD_POS;
    [[vk::location(1)]] float3 worldNormal : NORMAL;
    [[vk::location(2)]] float2 uv : TEXCOORD;
};

struct VSOutput {
    float4 position : SV_Position;
    Varyings varyings;
};

[shader("vertex")]
VSOutput VSMain(VSInput input) {
    VSOutput output;
    float4 worldPos = mul(draw.object.model, float4(input.position, 1.0));
    output.position = mul(draw.frame.viewProj, worldPos);
    output.varyings.worldPos = worldPos.xyz;
    output.varyings.worldNormal = mul(draw.object.normalMatrix, float4(input.normal, 0.0)).xyz;
    output.varyings.uv = input.uv;
    return output;
}

static const float PI = 3.14159265359;
static const float EPSILON = 1e-5;

// The BRDF and falloffs mirror raw_resources/shaders/pbr, whose modules need Vex's bindless resources.
float DistributionGGX(float NdotH, float roughness) {
    float a = roughness * roughness;
    float a2 = a * a;
    float denom = NdotH * NdotH * (a2 - 1.0) + 1.0;
    return a2 / max(PI * denom * denom, EPSILON);
}

float GeometrySchlickGGX(float NdotX, float roughness) {
    float r = roughness + 1.0;
    float k = (r * r) / 8.0;
    return NdotX / max(NdotX * (1.0 - k) + k, EPSILON);
}

float3 CookTorranceBRDF(float3 N, float3 V, float3 L, float3 baseColor, float metallic, float roughness) {
    float3 H = normalize(V + L);
    float NdotL = max(dot(N, L), 0.0);
    float NdotV = max(dot(N, V), 0.0);

    float3 F0 = lerp(float3(0.04), baseColor, metallic);
    float3 F = F0 + (1.0 - F0) * pow(saturate(1.0 - max(dot(H, V), 0.0)), 5.0);
    float NDF = DistributionGGX(max(dot(N, H), 0.0), roughness);
    float G = GeometrySchlickGGX(NdotV, roughness) * GeometrySchlickGGX(NdotL, roughness);

    float3 specular = NDF * G * F / max(4.0 * NdotV * NdotL, EPSILON);
    float3 diffuse = (1.0 - F) * (1.0 - metallic) * baseColor / PI;
    return (diffuse + specular) * NdotL;
}

float3 EvaluateLight(Light light, float3 worldPos, float3 N, float3 V, float3 baseColor, float metallic, float roughness) {
    if (light.type == LIGHT_TYPE_DIRECTIONAL)
        return CookTorranceBRDF(N, V, normalize(-light.direction), baseColor, metallic, roughness) * light.color;

    float3 toLight = light.position - worldPos;
    float distance = max(length(toLight), EPSILON);
    float3 L = toLight / distance;

    float rangeFalloff = saturate(1.0 - distance / light.range);
    float attenuation = rangeFalloff * rangeFalloff / (distance * distance);
    if (light.type == LIGHT_TYPE_SPOT) {
        float theta = dot(L, normalize(-light.direction));
        float cone = saturate((theta - light.spotAngleCos) / max(1.0 - light.spotAngleCos, EPSILON));
        attenuation *= cone * cone;
    }
    return CookTorranceBRDF(N, V, L, baseColor, metallic, roughness) * light.color * attenuation;
}

[shader("fragment")]
float4 PSMain(Varyings input) : SV_Target {
    float3 N = normalize(input.worldNormal);
    float3 V = normalize(draw.frame.cameraPos - input.worldPos);
    float3 baseColor = draw.object.baseColorFactor.rgb * baseColorTexture.Sample(input.uv).rgb;

    // Constant ambient, the same as pbr_forward.slang.
    float3 color = baseColor * 0.3 + draw.object.emissiveFactor;
    for (uint i = 0; i < draw.frame.lightCount; ++i)
        color += EvaluateLight(draw.frame.lights[i], input.worldPos, N, V, baseColor, draw.object.metallicFactor, draw.object.roughnessFactor);
    return float4(color, 1.0);
}
