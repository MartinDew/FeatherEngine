module;

#include <flecs.h>
#include <csignal>

module feather.main;

import std.compat;

namespace feather {

namespace {

// Headless has no window which in turn can't deliver quit events.
// this is the only exit condition. sig_atomic_t is the only type a signal
// handler may portably touch.
volatile std::sig_atomic_t quit_requested = 0;

void _on_terminate_signal(int) {
	quit_requested = 1;
}

} //namespace

DefaultEngine::DefaultEngine() {
	_rendering_server.init();
}

DefaultEngine::~DefaultEngine() = default;

#if BETA
inline void _setup_demo_scene(WorldSim& _world_sim) {
	// test script
	auto w = *_world_sim.get_world();
	Transform t1 { { 0, -1, -3 }, Quaternion::from_euler(1.f, 0, 0), Vector3::one };
	Transform t2 { { -2, -1, -3 }, Quaternion::from_euler(1.f, 0, 0), Vector3::one };
	Transform t3 { { 2, -1, -3 }, Quaternion::from_euler(1.f, 0, 0), Vector3::one };
	Transform t4 { { 0, 2, -3 }, Quaternion::from_euler(1.f, 0, 0), Vector3::one };

	auto material = make_ref<PBRMaterial>();
	material->set_diffuse_factor({ .7f, .7f, .0f });

	struct Move {};
	auto s = _world_sim.create_scene("Default Scene");
	_world_sim.set_active_scene(s);

	auto _ = w.entity("Box1")
					 .child_of(s)
					 .emplace<Transform>(t1)
					 .emplace<MeshInstance>(make_ref<BoxMesh>())
					 .emplace<MaterialInstance>(material)
					 .add<Move>();

	_ = w.entity("Box2")
				.child_of(s)
				.emplace<Transform>(t2)
				.emplace<MeshInstance>(make_ref<BoxMesh>())
				.emplace<MaterialInstance>(material)
				.add<Move>();

	w.entity(s, "Box3")
			.emplace<Transform>(t3)
			.emplace<MeshInstance>(make_ref<BoxMesh>())
			.emplace<MaterialInstance>(material)
			.add<Move>();

	w.entity("BoxChild").emplace<Transform>(t4).emplace<MeshInstance>(make_ref<BoxMesh>()).child_of(_);

	w.entity("Floor")
			.child_of(s)
			.emplace<Transform>(Vector3 { 0, -2, 0 }, Quaternion::identity, Vector3 { 200, 0.1f, 200 })
			.emplace<MeshInstance>(make_ref<BoxMesh>());

	Light l { .type = LightType::Directional,
			  .position = Vector3::zero,
			  .direction = -Vector3::one,
			  .color = Color(1.0f, 1.0f, 1.0f, 1.0f),
			  .intensity = 10.0f,
		      .range = 100,
			  .cast_shadows = true };
	w.entity(s, "Directional").emplace<Light>(std::move(l));

	// Light point_light {
	// 	      .type = LightType::Point,
	// 		  .position = Vector3::forward * 5,
	// 		  .direction = -Vector3::one,
	// 		  .color = Color(1.0f, 0, 0, 1.0f),
	// 		  .intensity = 100.0f,
	// 		  .range = 25,
	// 		  .cast_shadows = true };
	// w.entity(s, "Point").emplace<Light>(std::move(point_light));

	Light spot_light {
		.type = LightType::Spot,
		.position = Vector3::right * 5 + Vector3::up * 3,
		.direction = -Vector3::one,
		.color = Color(0, 1, .5, 1.0f),
		.intensity = 200.0f,
		.range = 35,
		.spot_angle = 45,
		.cast_shadows = true };
	w.entity(s, "Spot").emplace<Light>(std::move(spot_light));

	w.system<const MeshInstance, Transform>("Spin")
			.with<Move>()
			.kind(flecs::OnUpdate)
			.write<Transform>()
			.each([](flecs::iter& it, size_t, const MeshInstance& mi, Transform& t) {
				t.rotation = t.rotation * Quaternion::from_euler(static_cast<real_t>(it.delta_time()), 0, 0);
			});

	auto q = w.query_builder<Transform, MeshInstance, MaterialInstance*>("Test")
					 .with<ActiveScene>()
					 .optional()
					 .parent()
					 .cascade()
					 .build();

	q.each([](Entity e, Transform& t, MeshInstance mi, MaterialInstance* mat) { std::cout << e.name() << std::endl; });
}
#endif

bool DefaultEngine::run() {
	auto current_time = start_time;

	bool keep_running = true;

	// initialization
	ResourceLoader::get()->index_project();

	// Project extensions register their settings while indexing, so a value for anything else is a typo.
	for (const auto& [name, source] : EngineSettings::get()->get_unconsumed_overrides()) {
		const std::string_view source_name = EngineSettings::get_source_name(source);
		std::println(std::cerr, "warning: {} value for '{}' matches no setting", source_name, name);
	}

#if BETA
	if (is_dump_db()) {
		ClassDB::get()->print_db();
		return true;
	}
#endif

	_world_sim.init();

#if BETA
	if (is_demo()) {
		_setup_demo_scene(_world_sim);
	}
#endif

	// Installed in every mode: Ctrl+C on a windowed session should also shut
	// down through normal teardown, not just headless.
	std::signal(SIGINT, &_on_terminate_signal);
	std::signal(SIGTERM, &_on_terminate_signal);

	// update
	double accumulator = 0.0;
	while (keep_running && !quit_requested) {
		keep_running = _display_server.get_main_window().update();

		auto new_time = Clock::now();

		double frame_time = std::chrono::duration_cast<std::chrono::duration<double>>(new_time - current_time).count();
		current_time = new_time;

		accumulator += frame_time;
		_current_dt = simulation_time;
		while (accumulator >= simulation_time) {
			accumulator -= simulation_time;
			_world_sim.fixed_update(simulation_time);
		}

		_current_dt = frame_time;
		_world_sim.update(frame_time);

		// Tell the renderer to render here
		_rendering_server.update(frame_time);
	}

	_rendering_server.stop();

	return true;
}

} //namespace feather
