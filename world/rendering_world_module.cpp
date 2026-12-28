module;
#include <SDL3/SDL_events.h>
#include <SDL3/SDL_log.h>
#include <flecs.h>

module feather.world;

import std;

namespace feather {

// ----------- TEMPORARY -------------
Transform _camera_transform = {};

constexpr float sensitivity = 0.002f; // radians per pixel
constexpr float movement_speed = 10; // units/second

static void _update_camera_fps_translation(float dt)
{
	if (!SDL_GetWindowRelativeMouseMode(SDL_GetMouseFocus()))
		return;

	int num_keys;
	const bool* keys = SDL_GetKeyboardState(&num_keys);

	Vector3 delta = Vector3::zero;
	if (keys[SDL_SCANCODE_W]) delta += Vector3::forward;
	if (keys[SDL_SCANCODE_S]) delta += Vector3::backward;

	if (keys[SDL_SCANCODE_A]) delta += Vector3::left;
	if (keys[SDL_SCANCODE_D]) delta += Vector3::right;

	Vector3 up_down = Vector3::zero;
	if (keys[SDL_SCANCODE_Q]) up_down += Vector3::down;
	if (keys[SDL_SCANCODE_E]) up_down += Vector3::up;

	const Vector3 move = _camera_transform.rotation * delta + up_down;
	if (move != Vector3::zero)
	{
		_camera_transform.translate(movement_speed * move * dt);
	}
}

static void _update_camera_fps_rotation(float dt)
{
	Vector2 delta;
	SDL_MouseButtonFlags buttons = SDL_GetRelativeMouseState(&delta.x, &delta.y);

	bool set_relative = (buttons & SDL_BUTTON_MASK(SDL_BUTTON_RIGHT)) != 0;
	SDL_SetWindowRelativeMouseMode(SDL_GetMouseFocus(), set_relative);

	if (!SDL_GetWindowRelativeMouseMode(SDL_GetMouseFocus()))
		return;

	const Quaternion yaw = Quaternion::from_axis_angle(Vector3::up, -delta.x * sensitivity);
	const Quaternion pitch = Quaternion::from_axis_angle(Vector3::right, -delta.y * sensitivity);

	// pitch is local so should be in from of rotation, yaw is world so should be after
	_camera_transform.rotation = pitch * _camera_transform.rotation * yaw;
}

static void _update_camera_fps_controls(float dt)
{
	_update_camera_fps_rotation(dt);
	_update_camera_fps_translation(dt);
}
// ------------------

static void _begin_render_scene(const flecs::iter& it) {
	_update_camera_fps_controls(it.world().delta_time());
	auto* rs = RenderingServer::get();
	rs->begin_scene_frame();
	rs->set_camera_projection(Projection::create_perspective_fov(70.0f, 16.0f / 9.0f, 0.1f, 1000.0f));
	rs->set_camera_transform(_camera_transform);
	rs->set_environment({
		.type = RenderScene::EnvironmentSettings::Type::Atmosphere,
		.atmosphere_parameters = {}
	});
}

static void _update_meshes(Entity e, Transform transform, MeshInstance& mesh, MaterialInstance* mat) {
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
