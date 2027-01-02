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
import :renderer;
import feather.resources;

export namespace feather {

class Renderer;

class FEATHER_RENDERING_API RenderingServer : public Singleton<RenderingServer> {
	FCLASS(novtable);

	[[method]]
	static void _register_settings();

	std::unique_ptr<Renderer> _renderer = nullptr;
	ThreadSafeDelegate<Ref<Resource>>::id_t _load_listener = -1;
	ThreadSafeDelegate<SID>::id_t _unload_sid_listener = -1;
	ThreadSafeDelegate<RID>::id_t _unload_listener = -1;

	void _handle_resource_loaded(const Ref<Resource>& resource);
	void _handle_rid_unloaded(RID rid);

	std::array<RenderScene, 2> _buffers;
	std::atomic<int> _write_idx { 0 };
	std::atomic<bool> _dirty { false };
	spinlock _write_lock;
	std::mutex _wait_mutex;
	std::condition_variable _wait_cv;

	std::jthread _render_thread;

	void _run();
	void _render_function();

	static std::vector<String> _get_renderer_names();
	static String _get_default_renderer_name();

	std::atomic<bool> _needs_resize { false };
	// Cached from single_thread_setting in init(); commit_scene_frame reads it every frame.
	bool _single_thread = false;

public:
	static constexpr Setting<String> renderer_setting { "rendering/renderer" };
	static constexpr Setting<bool> single_thread_setting { "rendering/single_thread" };

	RenderingServer();
	~RenderingServer();

	void init();
	void update(double dt) const;
	void stop();

	void begin_scene_frame();
	void set_camera_transform(const Transform& transform);
	void set_camera_projection(const Projection& projection);
	void set_environment(const RenderScene::EnvironmentSettings& env);
	void add_entity(const RenderScene::EntityRender& entity);
	void add_light(const Light& light);
	void commit_scene_frame();

	template <class T> void use_renderer() { _renderer = std::make_unique<T>(); }
	void use_renderer(std::string_view name);

	void compile_shader(const Ref<Shader>& shader);

	// Releases what this server holds for the resource with this id; ignores ids it doesn't know. Runs on whichever
	// thread freed the resource.
	void free(SID sid);
};

} //namespace feather
