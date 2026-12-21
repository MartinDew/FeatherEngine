module;
#include <flecs.h>

module feather.world;

import std;

namespace feather {

inline void _begin_render_scene(const flecs::iter& it) {
	auto* rs = RenderingServer::get();
	rs->begin_scene_frame();
	const RenderTargetDesc main = rs->get_target_desc(rs->get_main_target());
	const float aspect = static_cast<float>(main.width) / static_cast<float>(main.height);
	rs->add_view(
			{
					.target = rs->get_main_target(),
					.camera_transform = {},
					.projection = Projection::create_perspective_fov(90.0f, aspect, 0.1f, 1000.0f),
			}
	);
}

inline void _update_meshes(Entity e, Transform transform, MeshInstance& mesh, MaterialInstance* mat) {
	RenderingServer::get()->add_entity({ transform, mesh.mesh->get_mesh_data(), mat ? mat->material : nullptr });
}

RenderingWorldModule::RenderingWorldModule(World world) {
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
