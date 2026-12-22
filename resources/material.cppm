module;

#include <framework/reflection_macros.h>
#ifndef FEATHER_REFLECTION_PARSER
#include "material.gen.h"
#endif

export module feather.resources:material;

import std;
import feather.framework;
import :resource;
import :shader;
import :texture;
import feather.math;
import feather.reflection;

export namespace feather {

class FEATHER_RESOURCES_API Material : public Resource {
	FCLASS();

protected:
	Ref<MaterialShader> _shader;

	// Todo : shader params

public:
	inline Ref<MaterialShader> get_shader() const { return _shader; }
};

class FEATHER_RESOURCES_API PlaceholderMaterial : public Material {
	FCLASS();

public:
	PlaceholderMaterial();
};

class FEATHER_RESOURCES_API ShaderMaterial : public Material {
	FCLASS();

public:
	inline void set_shader(Ref<MaterialShader> shader) { _shader = std::move(shader); }
};

FENUM()
enum class MaterialDomain : uint8_t
{
	Opaque,
	Transluscent,
	AlphaMasked
};

class FEATHER_RESOURCES_API PBRMaterial : public Material {
	FCLASS();

protected:
	// Textures
	Ref<Texture> _base_color_texture;
	Ref<Texture> _metallic_roughness_texture;
	Ref<Texture> _normal_texture;
	Ref<Texture> _emissive_texture;

	// Material factors (multiply with texture samples)
	[[get(public), set(public)]]
	Color _diffuse_factor = Color(1.0f, 1.0f, 1.0f, 1.0f);
	[[get(public), set(public)]]
	float _metallic_factor = 1.0f;
	[[get(public), set(public)]]
	float _roughness_factor = 1.0f;
	[[get(public), set(public)]]
	Color _emissive_factor = Color(0.0f, 0.0f, 0.0f, 1.0f);

	// Rendering options
	[[get(public), set(public)]]
	bool _alpha_blend = false;
	[[get(public), set(public)]]
	bool _double_sided = false;
	[[get(public), set(public)]]
	MaterialDomain _material_domain = MaterialDomain::Opaque;

public:
	PBRMaterial() = default;

	inline Color get_diffuse_factor() const { return _diffuse_factor; }
	inline void set_diffuse_factor(Color factor) { _diffuse_factor = factor; }
	inline float get_metallic_factor() const { return _metallic_factor; }
	inline float get_roughness_factor() const { return _roughness_factor; }
	inline Color get_emissive_factor() const { return _emissive_factor; }
	inline MaterialDomain get_domain() const { return _material_domain; }

	// Texture getters/setters
	inline void set_diffuse_texture(Ref<Texture> texture) { _base_color_texture = texture; }
	inline Ref<Texture> get_diffuse_texture() const { return _base_color_texture; }

	inline void set_metallic_roughness_texture(Ref<Texture> texture) { _metallic_roughness_texture = texture; }
	inline Ref<Texture> get_metallic_roughness_texture() const { return _metallic_roughness_texture; }

	inline void set_normal_texture(Ref<Texture> texture) { _normal_texture = texture; }
	inline Ref<Texture> get_normal_texture() const { return _normal_texture; }

	inline void set_emissive_texture(Ref<Texture> texture) { _emissive_texture = texture; }
	inline Ref<Texture> get_emissive_texture() const { return _emissive_texture; }
};

} //namespace feather
