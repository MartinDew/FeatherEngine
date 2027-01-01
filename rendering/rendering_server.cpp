module feather.rendering;

import std;

namespace feather {

void RenderingServer::_run() {
	_render_thread = std::jthread(bind_method(&RenderingServer::_render_function, this));
}

void RenderingServer::_render_function() {
	while (true) {
		bool stop_requested;
		{
			std::unique_lock lock(_wait_mutex);
			_wait_cv.wait(lock, [this] {
				return _dirty.load(std::memory_order_acquire) || _render_thread.get_stop_token().stop_requested();
			});
			_dirty.store(false, std::memory_order_release);
			stop_requested = _render_thread.get_stop_token().stop_requested();
		}

		if (stop_requested) {
			break;
		}

		if (_needs_resize.load(std::memory_order_relaxed)) {
			_renderer->_on_resize();
			_needs_resize.store(false, std::memory_order_relaxed);
		}

		RenderScene scene;
		{
			std::lock_guard lock(_write_lock);
			int read_idx = 1 - _write_idx.load(std::memory_order_relaxed);
			scene = _buffers[read_idx]; // O(1) COW copy
		}

		_renderer->_render_scene(scene);
	}
}

RenderingServer::RenderingServer() {
	_load_listener = ResourceRegistry::get()->on_load.subscribe([this](const Ref<Resource>& resource) {
		_on_resource_loaded(resource);
	});
	_unload_sid_listener = ResourceRegistry::get()->on_unload.subscribe([this](SID sid) {
		if (sid.is_valid())
			free(sid);
	});
	_unload_listener = ResourceRegistry::get()->on_unload_rid.subscribe([this](RID rid) {
		// The handle this server gave the resource. It doesn't give any yet, so there is never one to free.
		const SID sid;
		if (sid.is_valid())
			free(sid);
	});
}

RenderingServer::~RenderingServer() {
	ResourceRegistry::get()->on_load.remove(_load_listener);
	ResourceRegistry::get()->on_unload.remove(_unload_sid_listener);
	ResourceRegistry::get()->on_unload_rid.remove(_unload_listener);
	_render_thread.request_stop();
	_wait_cv.notify_all();
}

void RenderingServer::_register_settings() {
	EngineSettings& settings = *EngineSettings::get();
	settings.register_setting(
			{
					.name = String(renderer_setting.get_name()),
					.default_value = Variant(String()),
					.description = "The renderer backend; empty picks the first non-null one",
					.cli_long = "renderer",
					.get_allowed_values = &RenderingServer::_get_renderer_names,
					.user_scope = SettingScope::Machine,
			}
	);
	settings.register_setting(
			{
					.name = String(single_thread_setting.get_name()),
					.default_value = Variant(false),
					.description = "Render on the main thread instead of a render thread",
					.cli_long = "single-thread",
			}
	);
}

void RenderingServer::init() {
	// Use a null renderer in headless mode, otherwise use the renderer specified in the settings.
	// Eventually, it will be required to look into booting a renderer even if headless to support compute shaders among
	// other things.
	String renderer_name =
			DisplayServer::is_headless() ? String { NullRenderer::get_class_static().str() } : renderer_setting.get();
	if (renderer_name.empty())
		renderer_name = _get_default_renderer_name();

	_renderer = ClassDB::create_object<Renderer>(StaticString(renderer_name));
	fassert(_renderer.get(), std::format("Failed to create renderer of type {}", renderer_name));

	DisplayServer::get()->get_main_window().register_notification(
			Notification::WINDOW_RESIZED, [&flag = _needs_resize] { flag.store(true, std::memory_order_relaxed); }
	);

	_single_thread = single_thread_setting.get();

	// A render thread whose only job is to call a no-op isn't worth spawning.
	if (!DisplayServer::is_headless() && !_single_thread)
		_run();
}

std::vector<String> RenderingServer::_get_renderer_names() {
	std::vector<String> names;
	for (const StaticString& name : ClassDB::get_children_names("Renderer"_ss)) {
		const ClassInfo* info = ClassDB::get_class_info(name.str());
		if (info && !info->is_abstract)
			names.emplace_back(name.str());
	}
	return names;
}

String RenderingServer::_get_default_renderer_name() {
	const String null_name { NullRenderer::get_class_static().str() };
	for (String& name : _get_renderer_names()) {
		if (name != null_name)
			return name;
	}
	return null_name;
}

void RenderingServer::update(double dt) const {
	fassert(_renderer.get(), "no renderer set");
}

void RenderingServer::stop() {
	// Under the wait mutex so the render thread can't miss the wakeup between its predicate check and sleep.
	{
		std::lock_guard lock(_wait_mutex);
		_render_thread.request_stop();
	}
	_wait_cv.notify_all();
	if (_render_thread.joinable())
		_render_thread.join();
}

void RenderingServer::begin_scene_frame() {
	// Destroyed after the lock is released: dropping the last Ref to a resource runs ResourceRegistry::on_unload, whose
	// listeners may call back into this server.
	RenderScene old_scene;
	std::lock_guard lock(_write_lock);
	RenderScene& scene = _buffers[_write_idx.load(std::memory_order_relaxed)];
	old_scene = std::move(scene);
	scene.clear();
}

void RenderingServer::set_camera_transform(const Transform& transform) {
	std::lock_guard lock(_write_lock);
	_buffers[_write_idx.load(std::memory_order_relaxed)].set_camera_transform(transform);
}

void RenderingServer::set_camera_projection(const Projection& projection) {
	std::lock_guard lock(_write_lock);
	_buffers[_write_idx.load(std::memory_order_relaxed)].set_camera_projection(projection);
}

void RenderingServer::set_environment(const RenderScene::EnvironmentSettings& env) {
	std::lock_guard lock(_write_lock);
	_buffers[_write_idx.load(std::memory_order_relaxed)].set_environment(env);
}

void RenderingServer::add_entity(const RenderScene::EntityRender& entity) {
	std::lock_guard lock(_write_lock);
	_buffers[_write_idx.load(std::memory_order_relaxed)].add_entity(entity);
}

void RenderingServer::add_light(const Light& light) {
	std::lock_guard lock(_write_lock);
	_buffers[_write_idx.load(std::memory_order_relaxed)].add_light(light);
}

void RenderingServer::commit_scene_frame() {
	{
		std::lock_guard lock(_write_lock);
		int old_write = _write_idx.load(std::memory_order_relaxed);
		_write_idx.store(1 - old_write, std::memory_order_release);
		_dirty.store(true, std::memory_order_release);
	}

	if (_single_thread) {
		int read_idx = 1 - _write_idx.load(std::memory_order_acquire);
		_renderer->_render_scene(_buffers[read_idx]);
		_dirty.store(false, std::memory_order_relaxed);
	}
	else {
		_wait_cv.notify_one();
	}
}

void RenderingServer::use_renderer(std::string_view name) {
	_renderer = ClassDB::create_object<Renderer>(name);
	fassert(_renderer.get(), std::format("Failed to create renderer of type {}", name));
}

void RenderingServer::_on_resource_loaded(const Ref<Resource>& resource) {
	// Unimplemented. This is where the server will give the resource an SID. Runs on whichever thread loaded the
	// resource.
}

void RenderingServer::free(SID sid) {
	// Unimplemented: the server gives out no SIDs yet.
}

void RenderingServer::compile_shader(const Ref<Shader>& shader) {
	fassert(_renderer.get(), "no renderer set");
	_renderer->_compile_shader(*shader);
}

} //namespace feather
