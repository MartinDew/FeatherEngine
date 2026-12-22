export module feather.volcano_renderer:environment;

import Vex;
import feather.math;
import :buffer_view;
import :scene_definitions;

export namespace feather
{

struct RenderContext;

struct Environment
{
	void init(RenderContext& rc);
	void render(RenderContext& rc) const;
	vex::BindlessHandle update(RenderContext& rc, const RenderScene::EnvironmentSettings& env);

	inline RenderScene::EnvironmentSettings::Type get_type() { return _environment.type; }

private:
	RenderScene::EnvironmentSettings _cached_environment_settings{};

	RenderEnvironment _environment{};
	BufferView<RenderEnvironment::GPU> _environment_buffer;

	void _build(RenderContext& rc);
	void _cleanup_old_environment(RenderContext& rc, const RenderScene::EnvironmentSettings& env);
	void _set_no_environment(RenderContext& rc, const RenderScene::EnvironmentSettings& env);
	void _set_atmosphere_environment(RenderContext& rc, const RenderScene::EnvironmentSettings& env);
	void _set_skybox_environment(RenderContext& rc, const RenderScene::EnvironmentSettings& env);

	void _render_skybox(RenderContext& rc) const;
	void _render_atmosphere(RenderContext& rc) const;
};

} //namespace feather