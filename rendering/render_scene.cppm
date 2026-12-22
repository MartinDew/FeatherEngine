module;

#include <framework/reflection_macros.h>
#ifndef FEATHER_REFLECTION_PARSER
#include "render_scene.gen.h"
#endif

export module feather.rendering:render_scene;

import std.compat;
import feather.framework;
import feather.math;
import feather.reflection;
import feather.resources;

export namespace feather {

struct Light;

class FEATHER_RENDERING_API RenderScene : public Reflected {
	FCLASS();

public:
	struct EntityRender {
		Transform transform;
		const std::shared_ptr<MeshData> triangle_mesh;
		const Ref<Material> material;
		uint32_t entity_id = 0; // For debugging/identification
		bool cast_shadows = true;
		bool receive_shadows = true;
	};

	RenderScene();

	// With COW vectors, copies are cheap - they just increment ref count
	RenderScene(const RenderScene&);
	RenderScene& operator=(const RenderScene&);
	RenderScene(RenderScene&&) noexcept;
	RenderScene& operator=(RenderScene&&) noexcept;

	// Camera
	const Transform& get_camera_transform() const noexcept;
	void set_camera_transform(const Transform& transform);
	const Projection& get_camera_projection() const noexcept;
	void set_camera_projection(const Projection& projection);

	// Entity management
	void add_entity(const EntityRender& entity);
	void reserve_entities(size_t count);

	const CowVector<EntityRender>& get_entities() const noexcept;
	size_t get_entity_count() const noexcept;

	// Light management
	void add_light(const Light& light);
	void reserve_lights(size_t count);

	const CowVector<Light>& get_lights() const noexcept;
	size_t get_light_count() const noexcept;

	// Clear for reuse (triggers copy-on-write if shared)
	void clear();



	// Todo will probably move
	// Environment/Scene settings
	struct EnvironmentSettings {
		enum class Type
		{
			None = 0, // Uses ambient_color
			CubeMapSkybox = 1, // uses skybox_texture
			EquirectangularSkybox = 2, // uses skybox_texture
			Atmosphere = 3 // uses atmosphere_params
		} type = Type::None;

		Color ambient_color = Color(0.1f, 0.1f, 0.1f, 1.0f);

		struct AtmosphereParameters
		{
			Vector3 sun_direction = Vector3{ 1, 1, 1 }.normalized();
			Color sun_color_and_intensity = Color{ 1, 1, 1, 10 };

			// y = 0 -> 1 meter of the ground of the planet
			Vector3 atmosphere_center = Vector3::down * (6360 + 0.001);
			float top_atmosphere_height = 6460;
			float ground_height = 6360;
			float mie_scatt_scale = 1;
			float mie_extinction_scale = 1;
			float rayleigh_scale = 1;
			float ozone_scale = 1;

			bool operator==(const AtmosphereParameters&) const = default;
		} atmosphere_parameters;

		struct FogParameters
		{
			Color color = Color(0.5f, 0.6f, 0.7f, 1.0f);
			float density = 0.0f;
			float start = 0.0f;
			float end = 1000.0f;

			bool operator==(const FogParameters&) const = default;
		} fog_parameters;

		Ref<Texture> skybox_texture;

		bool operator==(const EnvironmentSettings&) const = default;
	};



	const EnvironmentSettings& get_environment() const noexcept;
	void set_environment(const EnvironmentSettings& env);

private:
	Transform _camera_transform;
	Projection _camera_projection;
	CowVector<EntityRender> _entities;
	CowVector<Light> _lights;
	EnvironmentSettings _environment;
};

} //namespace feather
