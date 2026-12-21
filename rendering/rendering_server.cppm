module;

#include <framework/reflection_macros.h>

#ifndef FEATHER_REFLECTION_PARSER
#include "rendering_server.gen.h"
#endif

export module feather.rendering:rendering_server;

import std;
import feather.framework;
import feather.core;
import :render_scene;
import :render_target;
import :renderer;
import feather.resources;

export namespace feather {

class Renderer;

class FEATHER_RENDERING_API RenderingServer : public Singleton<RenderingServer> {
	FCLASS(novtable);

	[[method]]
	static void _register_settings();

	std::unique_ptr<Renderer> _renderer = nullptr;

	std::array<RenderScene, 2> _buffers;
	std::atomic<int> _write_idx { 0 };
	std::atomic<bool> _dirty { false };
	spinlock _write_lock;
	std::mutex _wait_mutex;
	std::condition_variable _wait_cv;

	std::jthread _render_thread;

	void _run();
	void _render_function();
	// Applies a pending resize, then renders scene; shared by the render thread and the single-thread path.
	void _render_frame(const RenderScene& scene);

	static std::vector<String> _get_renderer_names();
	static String _get_default_renderer_name();

	// Main-thread view of every target; the renderer's own state is only touched by queued commands.
	std::unordered_map<RID, RenderTargetDesc> _targets;
	size_t _next_target_id = 1;
	RID _main_target;

	// Applied at the start of the next frame, on whichever thread renders.
	std::vector<std::function<void(Renderer&)>> _pending_commands;
	// Served after the frame is drawn, so the first rendered frame already has content to read.
	std::vector<std::pair<RID, ReadbackRequest>> _pending_readbacks;
	spinlock _commands_lock;

	// Main thread only; copied into every frame, for views no world system resubmits.
	std::vector<RenderView> _persistent_views;
	std::vector<RenderBlit> _persistent_blits;

	void _run_commands();
	void _serve_readbacks();
	void _queue_command(std::function<void(Renderer&)> command);
	void _on_main_window_resized();
	// Negative until init() subscribes.
	DisplayServer::EventDelegate::id_t _display_subscription = -1;
	void _adopt_renderer(std::unique_ptr<Renderer> renderer);
	// Cached from single_thread_setting in init(); commit_scene_frame reads it every frame.
	bool _single_thread = false;
	// The render thread owns a hardware thread the scheduler would otherwise run a worker on.
	bool _holds_reserved_thread = false;

public:
	static constexpr Setting<String> renderer_setting { "rendering/renderer" };
	static constexpr Setting<bool> single_thread_setting { "rendering/single_thread" };
	// Registered only in non-production builds.
	static constexpr Setting<bool> readback_test_setting { "rendering/readback_test" };

	RenderingServer();
	~RenderingServer();

	void init();
	void update(double dt) const;
	void stop();

	void begin_scene_frame();
	void add_view(const RenderView& view);
	void set_environment(const RenderScene::EnvironmentSettings& env);
	void add_entity(const RenderScene::EntityRender& entity);
	void add_light(const Light& light);
	void commit_scene_frame();

	// Main thread only.
	RID get_main_target() const { return _main_target; }
	RenderTargetDesc get_target_desc(RID target) const;
	RID create_texture_target(uint32_t width, uint32_t height, RenderTargetFormat format = RenderTargetFormat::DEFAULT);
	void resize_target(RID target, uint32_t width, uint32_t height);
	void destroy_target(RID target);
	ReadbackRequest request_readback(RID target);
	void add_persistent_view(const RenderView& view);
	void add_persistent_blit(const RenderBlit& blit);

	template <class T> void use_renderer() { _adopt_renderer(std::make_unique<T>()); }
	void use_renderer(std::string_view name);

	void compile_shader(const Ref<Shader>& shader);
};

} //namespace feather
