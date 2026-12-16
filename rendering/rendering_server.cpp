module feather.rendering;

import std;

namespace feather {

RenderingServer* RenderingServer::_instance = nullptr;

void RenderingServer::_run() {
	_holds_reserved_thread = JobScheduler::get()->reserve_thread();
	_render_thread = std::jthread(bind_method(&RenderingServer::_render_function, this));
}

void RenderingServer::_render_frame(const RenderScene& scene) {
	std::vector<std::function<void(Renderer&)>> commands;
	{
		std::lock_guard lock(_commands_lock);
		commands.swap(_pending_commands);
	}
	for (auto& command : commands)
		command(*_renderer);

	_renderer->_render_scene(scene);
}

void RenderingServer::_queue_command(std::function<void(Renderer&)> command) {
	std::lock_guard lock(_commands_lock);
	_pending_commands.push_back(std::move(command));
}

void RenderingServer::_on_main_window_resized() {
	_queue_command([](Renderer& renderer) { renderer._reload_shaders(); });

	const auto [width, height] = DisplayServer::get().get_main_window().get_size();
	if (width <= 0 || height <= 0)
		return;

	RenderTargetDesc& desc = _targets.at(_main_target);
	desc.width = static_cast<uint32_t>(width);
	desc.height = static_cast<uint32_t>(height);
	_queue_command([target = _main_target, w = desc.width, h = desc.height](Renderer& renderer) {
		renderer._resize_target(target, w, h);
	});
}

// The renderer starts with no targets, so a replacement has to be told about every live one.
void RenderingServer::_adopt_renderer(std::unique_ptr<Renderer> renderer) {
	fassert(renderer.get(), "Failed to create a renderer");
	_renderer = std::move(renderer);
	for (const auto& [target, desc] : _targets)
		_renderer->_create_target(target, desc);
}

RenderTargetDesc RenderingServer::get_target_desc(RID target) const {
	const auto it = _targets.find(target);
	fassert(it != _targets.end(), "get_target_desc: unknown render target");
	return it->second;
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

		RenderScene scene;
		{
			std::lock_guard lock(_write_lock);
			int read_idx = 1 - _write_idx.load(std::memory_order_relaxed);
			scene = _buffers[read_idx]; // O(1) COW copy
		}

		_render_frame(scene);
	}
}

RenderingServer::RenderingServer() {
	fassert(!_instance);
	_instance = this;
}

RenderingServer::~RenderingServer() {
	stop();
	_instance = nullptr;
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

	// No render thread yet, so the main target can be created directly.
	const auto [width, height] = DisplayServer::get().get_main_window().get_size();
	_main_target = RID { _next_target_id++ };
	_targets[_main_target] = RenderTargetDesc {
		.kind = RenderTargetKind::WINDOW,
		.width = static_cast<uint32_t>(width),
		.height = static_cast<uint32_t>(height),
	};

	auto renderer = ClassDB::create_object<Renderer>(StaticString(renderer_name));
	fassert(renderer.get(), std::format("Failed to create renderer of type {}", renderer_name));
	_adopt_renderer(std::move(renderer));

	DisplayServer::get().get_main_window().register_notification(Notification::WINDOW_RESIZED, [this] {
		_on_main_window_resized();
	});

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
	if (_holds_reserved_thread) {
		JobScheduler::get()->drop_thread();
		_holds_reserved_thread = false;
	}
}

void RenderingServer::begin_scene_frame() {
	std::lock_guard lock(_write_lock);
	_buffers[_write_idx.load(std::memory_order_relaxed)].clear();
}

void RenderingServer::add_view(const RenderView& view) {
	std::lock_guard lock(_write_lock);
	_buffers[_write_idx.load(std::memory_order_relaxed)].add_view(view);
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
		_render_frame(_buffers[read_idx]);
		_dirty.store(false, std::memory_order_relaxed);
	}
	else {
		_wait_cv.notify_one();
	}
}

void RenderingServer::use_renderer(std::string_view name) {
	_adopt_renderer(ClassDB::create_object<Renderer>(name));
}

void RenderingServer::compile_shader(const std::shared_ptr<Shader>& shader) {
	fassert(_renderer.get(), "no renderer set");
	_renderer->_compile_shader(*shader);
}

RenderingServer* RenderingServer::get() {
	fassert(_instance, "instance not yet initialized for RenderingServer");
	return _instance;
}

} //namespace feather
