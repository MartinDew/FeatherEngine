module;
#include <SDL3/SDL_events.h>
#include <SDL3/SDL_log.h>
#include <flecs.h>

module feather.world;

import std;

namespace feather {

Transform _camera_transform = {};

inline void _update_camera_translation(float dt)
{
	if (!SDL_GetWindowRelativeMouseMode(SDL_GetMouseFocus()))
		return;

	int num_keys;
	const bool* keys = SDL_GetKeyboardState(&num_keys);

	Vector3 delta = Vector3::zero;
	if (keys[SDL_SCANCODE_W]) delta += Vector3::backward;
	if (keys[SDL_SCANCODE_S]) delta += Vector3::forward;

	if (keys[SDL_SCANCODE_A]) delta += Vector3::right;
	if (keys[SDL_SCANCODE_D]) delta += Vector3::left;

	if (keys[SDL_SCANCODE_Q]) delta += Vector3::up;
	if (keys[SDL_SCANCODE_E]) delta += Vector3::down;

	if (delta != Vector3::zero)
	{
		_camera_transform.translate(10 * delta * dt);
	}
}

inline void _update_camera_rotation(float dt)
{
	Vector2 delta;
	auto buttons = SDL_GetRelativeMouseState(&delta.x, &delta.y);

	bool set_relative = (buttons & SDL_BUTTON_MASK(SDL_BUTTON_RIGHT)) != 0;
	SDL_SetWindowRelativeMouseMode(SDL_GetMouseFocus(), set_relative);

	if (!SDL_GetWindowRelativeMouseMode(SDL_GetMouseFocus()))
		return;

	float length = delta.length();
	if (length < 0.001)
		return;

	delta.normalize();

	const Quaternion rotx = Quaternion::from_axis_angle(Vector3::up, delta.x);
	const Quaternion roty = Quaternion::from_axis_angle(Vector3::right, delta.y);

	auto q = _camera_transform.rotation;

	if (rotx != Quaternion::identity) {
		q = Quaternion::identity.slerp(rotx, 50 * length * dt) * q;
	}
	if (roty != Quaternion::identity) {
		q = q * Quaternion::identity.slerp(roty, 50 * length * dt);
	}
	_camera_transform.rotation = q;
}

void _update_camera(float dt)
{
	_update_camera_translation(dt);
	_update_camera_rotation(dt);
}

inline void _begin_render_scene(const flecs::iter& it) {
	_update_camera(it.world().delta_time());
	auto* rs = RenderingServer::get();
	rs->begin_scene_frame();
	rs->set_camera_projection(Projection::create_perspective_fov(90.0f, 16.0f / 9.0f, 0.1f, 1000.0f));
	rs->set_camera_transform(_camera_transform);
	rs->set_environment({
		.type = RenderScene::EnvironmentSettings::Type::Atmosphere,
		.atmosphere_parameters = {}
	});
}

inline void _update_meshes(Entity e, Transform transform, MeshInstance& mesh, MaterialInstance* mat) {
	RenderingServer::get()->add_entity({ transform, mesh.mesh->get_mesh_data(), mat ? mat->material : nullptr });
}

RenderingWorldModule::RenderingWorldModule(World world)
{
	_camera_transform.rotation = Quaternion::from_axis_angle(Vector3::up, 20);
	std::println("importing module {} ", get_class_static());
	world.module<Type>();
	// Registers Transform under its name before the systems below use it.
	world.import<MathWorldModule>();

	world.system("Begin Render Scene").kind(flecs::PreStore).run(&_begin_render_scene);

	world.system<Transform, MeshInstance, MaterialInstance*>("Fill Render Scene")
			.with<ActiveScene>()
			.up()
			.kind(flecs::PreStore)
			.multi_threaded(false)
			.each(_update_meshes);

	world.system<const Light>("Fill lights")
			.kind(flecs::PreStore)
			.with<ActiveScene>()
			.up()
			.each([](Entity e, const Light& light) { RenderingServer::get()->add_light(light); });

	world.system("Commit Render Scene").kind(flecs::OnStore).run([](const flecs::iter&) {
		RenderingServer::get()->commit_scene_frame();
	});
}

} //namespace feather
