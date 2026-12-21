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
	material->set_base_color_factor({ .7f, .7f, .0f });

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

	auto dir = Vector3 { -0.5f, -1.0f, -1.f };
	Light l { .type = LightType::Directional,
			  .position = Vector3::zero,
			  .direction = dir,
			  .color = Color(1.0f, 1.0f, 1.0f, 1.0f),
			  .intensity = 10.0f,
			  .cast_shadows = true };
	w.entity(s, "Directional").emplace<Light>(std::move(l));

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

#if BETA
	// A second camera drawn into a texture and copied into the window's corner.
	RID demo_target;
	if (is_demo()) {
		demo_target = _rendering_server.create_texture_target(480, 270);
		_rendering_server.add_persistent_view(
				{
						.target = demo_target,
						.camera_transform = { { 0, 3, 0 }, Quaternion::from_euler(0, -0.7f, 0), Vector3::one },
						.projection = Projection::create_perspective_fov(90.0f, 16.0f / 9.0f, 0.1f, 1000.0f),
				}
		);
		_rendering_server.add_persistent_blit(
				{ .source = demo_target, .destination = _rendering_server.get_main_target(), .x = 16, .y = 16 }
		);
	}

	const bool readback_test = RenderingServer::readback_test_setting.get();
	if (readback_test && !demo_target.is_valid()) {
		std::println(std::cerr, "readback test: needs --demo");
		return false;
	}
	// The same shot as the demo target from another spot, so the test can tell that each view used its own camera.
	RID control_target;
	if (readback_test) {
		control_target = _rendering_server.create_texture_target(480, 270);
		_rendering_server.add_persistent_view(
				{
						.target = control_target,
						.camera_transform = { { 0, 3, 4 }, Quaternion::from_euler(0, -0.7f, 0), Vector3::one },
						.projection = Projection::create_perspective_fov(90.0f, 16.0f / 9.0f, 0.1f, 1000.0f),
				}
		);
	}
	std::optional<ReadbackRequest> readback;
	std::optional<ReadbackRequest> control_readback;
	int frame_count = 0;
#endif
	bool passed = true;

	// Installed in every mode: Ctrl+C on a windowed session should also shut
	// down through normal teardown, not just headless.
	std::signal(SIGINT, &_on_terminate_signal);
	std::signal(SIGTERM, &_on_terminate_signal);

	// update
	double accumulator = 0.0;
	while (keep_running && !quit_requested) {
		keep_running = _display_server.process_events();
		if (_display_server.get_input().is_key_just_pressed(Key::F11)) {
			Window& window = _display_server.get_main_window();
			window.set_fullscreen_mode(
					window.get_fullscreen_mode() == Window::FullscreenMode::WINDOWED
							? Window::FullscreenMode::FULLSCREEN
							: Window::FullscreenMode::WINDOWED
			);
		}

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

#if BETA
		if (readback_test) {
			if (++frame_count == 30) {
				readback = _rendering_server.request_readback(demo_target);
				control_readback = _rendering_server.request_readback(control_target);
			}
			else if (readback && readback->is_done() && control_readback->is_done()) {
				// Texture targets clear to zero, so any other byte was drawn.
				const ReadbackResult& result = readback->get_result();
				passed = std::ranges::any_of(result.data, [](std::byte b) { return b != std::byte { 0 }; }) &&
						result.data != control_readback->get_result().data;
				std::println("readback test: {}", passed ? "passed" : "failed");
				keep_running = false;
			}
		}
#endif
	}

	_rendering_server.stop();

	return passed;
}

} //namespace feather
